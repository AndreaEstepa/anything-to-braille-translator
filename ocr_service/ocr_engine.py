"""Reconocimiento de texto en fotos: EasyOCR en CPU más el preprocesado que
lo hace fiable con fotos de móvil (giro EXIF, orientación, inclinación) y la
unión de las detecciones en líneas. No sabe nada de HTTP ni del ESP32."""
import os
import re
from io import BytesIO
from threading import Lock
from typing import List, Tuple

import easyocr
import numpy as np
from PIL import Image, ImageFilter, ImageOps, UnidentifiedImageError


class InvalidImage(ValueError):
    """Los bytes recibidos no son una imagen."""


class ImageTooLarge(ValueError):
    """La imagen tiene más píxeles de los permitidos."""

MAX_IMAGE_PIXELS = 25_000_000
# lado mayor con el que se hace el OCR: una foto de móvil de 4000 px no se lee
# mejor que a 1600 px y tarda mucho más (la web ya la reduce antes de subirla)
MAX_OCR_SIDE = 1600

# orden en el que se prueban las orientaciones: primero la normal y luego
# la más habitual en fotos hechas con el móvil (boca abajo)
ORIENTATIONS = (0, 180, 90, 270)
# orden cuando las líneas de texto van en vertical (foto de lado)
SIDEWAYS_ORIENTATIONS = (90, 270, 0, 180)
# el texto se considera vertical si su perfil por columnas es al menos esta
# proporción mejor que por filas
VERTICAL_TEXT_MARGIN = 1.2
# si una orientación alcanza esta confianza media ya no se prueban las demás
GOOD_ORIENTATION_SCORE = 0.6
# inclinación máxima (en grados) que se intenta corregir
MAX_SKEW_ANGLE = 15.0
# por debajo de esta inclinación no merece la pena girar la imagen
MIN_SKEW_ANGLE = 0.3
# tamaño de la miniatura con la que se calcula la inclinación
SKEW_THUMBNAIL_SIZE = 800
# dos trozos son de la misma línea si se solapan en vertical al menos esta
# proporción de la altura de la letra...
MIN_LINE_OVERLAP = 0.5
# ...y el hueco entre ellos no supera estas veces la altura de la letra
MAX_WORD_GAP = 3.0

# una detección de EasyOCR: (caja de 4 puntos, texto, confianza)
Detection = Tuple[List[List[float]], str, float]


def get_languages() -> List[str]:
    #español e inglés
    language_setting = os.getenv("A2B_OCR_LANGUAGES", "es,en")
    language_names = language_setting.split(",")
    languages = []
    for language_name in language_names:
        clean_language_name = language_name.strip()

        if clean_language_name == "":
            raise ValueError("A2B_OCR_LANGUAGES debe contener idiomas separados por comas")
        languages.append(clean_language_name)
    return languages


def create_reader(languages: List[str],) -> easyocr.Reader:
    # EasyOCR carga aquí el super super modelo preentrenado
    return easyocr.Reader(languages, gpu=False, verbose=False)


def decode_image(image_bytes: bytes) -> Image.Image:
    #ahora se abre la imagen desde los bytes recibidos por la API.
    try:
        image_file = BytesIO(image_bytes)
        with Image.open(image_file) as opened_image:
            image_width = opened_image.width
            image_height = opened_image.height
            image_pixels = image_width * image_height
            if image_pixels > MAX_IMAGE_PIXELS:
                raise ImageTooLarge("La imagen supera el límite de píxeles permitido")
            opened_image.load()
            # los móviles guardan la foto "tumbada" y apuntan el giro en el EXIF,
            # así que primero se aplica ese giro para tener la imagen como se ve
            upright_image = ImageOps.exif_transpose(opened_image)
            color_image = upright_image.convert("RGB")
            if max(color_image.size) > MAX_OCR_SIDE:
                color_image.thumbnail((MAX_OCR_SIDE, MAX_OCR_SIDE), Image.LANCZOS)
            return color_image
    except (UnidentifiedImageError, OSError, Image.DecompressionBombError) as error:
        raise InvalidImage("El archivo enviado no es una imagen válida") from error


def _ink_image(image: Image.Image):
    #miniatura en blanco y negro donde la tinta es blanca y el fondo negro;
    #devuelve None si casi no hay tinta
    gray_image = image.convert("L")
    gray_image.thumbnail((SKEW_THUMBNAIL_SIZE, SKEW_THUMBNAIL_SIZE))

    #el fondo de una foto no es uniforme (sombras), así que se compara cada
    #píxel con el fondo borroso de su zona: la tinta es bastante más oscura
    background = gray_image.filter(ImageFilter.BoxBlur(15))
    gray_values = np.asarray(gray_image, dtype=np.int16)
    background_values = np.asarray(background, dtype=np.int16)
    ink_mask = (background_values - gray_values) > 20
    if ink_mask.sum() < 50:
        return None
    return Image.fromarray((ink_mask * 255).astype(np.uint8))


def _projection_score(ink_image: Image.Image, angle: float) -> float:
    #si las líneas están rectas, las filas alternan entre mucha tinta y
    #nada de tinta, y la varianza de la suma por filas es máxima
    rotated = ink_image.rotate(angle, resample=Image.BILINEAR, fillcolor=0)
    row_sums = np.asarray(rotated, dtype=np.float64).sum(axis=1)
    return float(np.var(row_sums))


def _coarse_angles() -> np.ndarray:
    return np.arange(-MAX_SKEW_ANGLE, MAX_SKEW_ANGLE + 0.5, 1.0)


def estimate_skew_angle(image: Image.Image) -> float:
    #calcula cuántos grados hay que girar la imagen para que las líneas
    #de texto queden horizontales (método del perfil de proyección)
    ink_image = _ink_image(image)
    if ink_image is None:
        return 0.0

    def projection_score(angle: float) -> float:
        return _projection_score(ink_image, angle)

    #primero una búsqueda gruesa de grado en grado y luego fina alrededor
    best_angle = max(_coarse_angles(), key=projection_score)
    fine_angles = np.arange(best_angle - 1.0, best_angle + 1.05, 0.1)
    fine_angles = np.clip(fine_angles, -MAX_SKEW_ANGLE, MAX_SKEW_ANGLE)
    best_angle = max(fine_angles, key=projection_score)
    return float(best_angle)


def text_is_vertical(image: Image.Image) -> bool:
    #mira si las líneas de texto van de arriba abajo (foto de lado) sin pasar
    #por el OCR: se compara el mejor perfil de proyección por filas con el
    #mejor por columnas (la imagen girada 90 grados)
    ink_image = _ink_image(image)
    if ink_image is None:
        return False
    sideways_ink = ink_image.transpose(Image.Transpose.ROTATE_90)
    horizontal_score = max(_projection_score(ink_image, angle) for angle in _coarse_angles())
    vertical_score = max(_projection_score(sideways_ink, angle) for angle in _coarse_angles())
    #solo se cambia el orden si está claro; si hay duda se sigue con el normal
    return vertical_score > VERTICAL_TEXT_MARGIN * horizontal_score


def orientations_to_try(image: Image.Image) -> Tuple[int, ...]:
    #si el texto está de lado se prueban primero los giros de 90 y 270 grados;
    #los otros dos quedan detrás por si acaso
    if text_is_vertical(image):
        return SIDEWAYS_ORIENTATIONS
    return ORIENTATIONS


def deskew_image(image: Image.Image) -> Image.Image:
    #endereza fotos ligeramente torcidas
    angle = estimate_skew_angle(image)
    if abs(angle) < MIN_SKEW_ANGLE:
        return image
    return image.rotate(angle, resample=Image.BICUBIC, expand=True, fillcolor=(255, 255, 255))


def score_detections(detections: List[Detection]) -> float:
    #confianza media ponderada por la longitud del texto: así un "0" suelto
    #con confianza 1.0 no pesa lo mismo que una frase entera
    total_characters = 0
    weighted_confidence = 0.0
    for _, text, confidence in detections:
        characters = len(text.strip())
        total_characters = total_characters + characters
        weighted_confidence = weighted_confidence + confidence * characters
    if total_characters == 0:
        return 0.0
    return weighted_confidence / total_characters


def _vertical_overlap_ratio(first: dict, second: dict) -> float:
    #qué parte de la caja más baja queda a la misma altura que la otra caja
    overlap = min(first["bottom"], second["bottom"]) - max(first["top"], second["top"])
    smaller_height = min(first["height"], second["height"])
    return overlap / smaller_height


def _nearest_neighbour(box: dict, boxes: List[dict], to_the_right: bool):
    #busca el trozo de texto que va justo a continuación (o justo antes)
    #en la misma línea: tiene que estar a la misma altura y cerca en horizontal
    nearest = None
    nearest_gap = None
    for other in boxes:
        if other is box:
            continue
        if to_the_right:
            if other["center_x"] <= box["center_x"]:
                continue
            gap = other["left"] - box["right"]
        else:
            if other["center_x"] >= box["center_x"]:
                continue
            gap = box["left"] - other["right"]
        smaller_height = min(box["height"], other["height"])
        #si se pisan mucho en horizontal no son trozos seguidos (por ejemplo
        #una línea larga y otra que empieza debajo)
        if gap > MAX_WORD_GAP * smaller_height or gap < -smaller_height:
            continue
        if _vertical_overlap_ratio(box, other) < MIN_LINE_OVERLAP:
            continue
        if nearest_gap is None or gap < nearest_gap:
            nearest = other
            nearest_gap = gap
    return nearest


def fix_isolated_zero(text: str) -> str:
    #EasyOCR suele leer la conjunción "o" como un cero. Un "0" suelto entre
    #dos palabras ("web 0 código") casi seguro que es una "o"; si al lado
    #hay números ("1 0 2") se deja como está
    return re.sub(r"(?<=[^\W\d_]) 0 (?=[^\W\d_])", " o ", text)


def group_into_lines(detections: List[Detection]) -> List[Tuple[str, float]]:
    #EasyOCR devuelve trozos de texto sueltos y no siempre en orden de
    #lectura. Aquí se juntan los trozos de una misma línea y se ordenan de
    #arriba abajo y de izquierda a derecha.
    boxes = []
    for points, text, confidence in detections:
        clean_text = str(text).strip()
        if clean_text == "":
            continue
        xs = [float(point[0]) for point in points]
        ys = [float(point[1]) for point in points]
        boxes.append({
            "left": min(xs),
            "right": max(xs),
            "top": min(ys),
            "bottom": max(ys),
            "center_x": (min(xs) + max(xs)) / 2,
            "center_y": (min(ys) + max(ys)) / 2,
            "height": max(max(ys) - min(ys), 1.0),
            "text": clean_text,
            "confidence": float(confidence),
        })

    #en una foto con perspectiva cada línea puede tener una inclinación
    #distinta, así que no se compara con una altura global: cada trozo se
    #encadena con su vecino inmediato y cada cadena es una línea
    line_of = list(range(len(boxes)))

    def find_line(index: int) -> int:
        while line_of[index] != index:
            line_of[index] = line_of[line_of[index]]
            index = line_of[index]
        return index

    index_of = {id(box): index for index, box in enumerate(boxes)}
    for index, box in enumerate(boxes):
        for to_the_right in (True, False):
            neighbour = _nearest_neighbour(box, boxes, to_the_right)
            if neighbour is not None:
                line_of[find_line(index)] = find_line(index_of[id(neighbour)])

    lines_by_id = {}
    for index, box in enumerate(boxes):
        lines_by_id.setdefault(find_line(index), []).append(box)
    lines = list(lines_by_id.values())
    for line in lines:
        line.sort(key=lambda item: item["left"])
    #las líneas se ordenan por la altura de su primer trozo (el de la izquierda)
    lines.sort(key=lambda line: line[0]["center_y"])

    result: List[Tuple[str, float]] = []
    for line in lines:
        line_text = " ".join(item["text"] for item in line)
        #los signos de puntuación van pegados a la palabra anterior
        line_text = re.sub(r"\s+([.,;:!?)\]])", r"\1", line_text)
        line_text = fix_isolated_zero(line_text)
        line_detections = [(None, item["text"], item["confidence"]) for item in line]
        line_confidence = round(score_detections(line_detections), 4)
        result.append((line_text, line_confidence))
    return result


def read_text(reader: easyocr.Reader, lock: Lock, image: Image.Image,) -> List[Tuple[str, float]]:
    #se prueban las orientaciones posibles (foto normal, boca abajo o de lado)
    #y nos quedamos con la que EasyOCR lee con más confianza
    best_detections: List[Detection] = []
    best_score = -1.0
    for orientation in orientations_to_try(image):
        if orientation == 0:
            oriented_image = image
        else:
            oriented_image = image.rotate(orientation, expand=True)
        straight_image = deskew_image(oriented_image)
        image_array = np.asarray(straight_image)

        #hay que no usar el mismo lector a la vez desdelas fiferentes peticiones
        with lock:
            detections = reader.readtext(image_array, detail=1, paragraph=False,)
        score = score_detections(detections)
        if score > best_score:
            best_score = score
            best_detections = detections
        if score >= GOOD_ORIENTATION_SCORE:
            break
    return group_into_lines(best_detections)
