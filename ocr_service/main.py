import os
from contextlib import asynccontextmanager
from io import BytesIO
from threading import Lock
from typing import AsyncIterator, List, Tuple

import easyocr
import numpy as np
from fastapi import FastAPI, File, HTTPException, UploadFile
from fastapi.concurrency import run_in_threadpool
from PIL import Image, UnidentifiedImageError
from pydantic import BaseModel
MAX_IMAGE_BYTES = 10 * 1024 * 1024
MAX_IMAGE_PIXELS = 25_000_000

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


class OcrLine(BaseModel):
    #texto de una lina y confianza que da el OCR
    text: str
    confidence: float


class OcrResponse(BaseModel):
    #Texto completo y tambien el resultado seprado por lineas
    text: str
    lines: List[OcrLine]


class HealthResponse(BaseModel):
    #informa de que el servicio está activo y qué idiomas usa
    status: str
    model: str
    languages: List[str]


def create_reader(languages: List[str],) -> easyocr.Reader:
    # EasyOCR carga aquí el super super modelo preentrenado
    return easyocr.Reader(languages, gpu=False, verbose=False)


@asynccontextmanager
async def lifespan(app: FastAPI) -> AsyncIterator[None]:
    #se lee ahora la configuración y preparamos elOCR al arrancar.
    app.state.languages = get_languages()
    app.state.reader = create_reader(app.state.languages)
    app.state.ocr_lock = Lock()
    yield
    #ya no se necesita guardar el lector al cerrar la app
    app.state.reader = None

app = FastAPI(title="Anything to Braille OCR", lifespan=lifespan)

def decode_image(image_bytes: bytes) -> np.ndarray:
    #ahora se abre la imagen desde los bytes recibidos por la API.
    try:
        image_file = BytesIO(image_bytes)
        with Image.open(image_file) as opened_image:
            image_width = opened_image.width
            image_height = opened_image.height
            image_pixels = image_width * image_height
            if image_pixels > MAX_IMAGE_PIXELS:
                raise HTTPException(status_code=413,detail="La imagen supera el límite de píxeles permitido",)
            opened_image.load()
            color_image = opened_image.convert("RGB")
            image_array = np.asarray(color_image)
            return image_array
    except HTTPException:
        raise
    except (UnidentifiedImageError, OSError, Image.DecompressionBombError) as error:
        raise HTTPException(status_code=400,detail="El archivo enviado no es una imagen válida",) from error

@app.get("/health", response_model=HealthResponse)
async def health() -> HealthResponse:
    #el endpoint permite cmprobar que el srvicio está list
    return HealthResponse(
        status="ready",
        model="EasyOCR",
        languages=app.state.languages,
    )

@app.post("/ocr", response_model=OcrResponse)
async def recognize_text(
    file: UploadFile = File(...),
) -> OcrResponse:
    #se lee un byte más que el máximo para detectar archivos demasiado grandes
    image_bytes = await file.read(MAX_IMAGE_BYTES + 1)
    if len(image_bytes) > MAX_IMAGE_BYTES:
        raise HTTPException(status_code=413,detail="La imagen supera el límite de tamaño permitido",)
    image_array = decode_image(image_bytes)
    reader = app.state.reader
    reader_lock = app.state.ocr_lock

    #la lectura puede tardar, por eso NO NO NO bloqueamos el servidorweb
    recognized_lines = await run_in_threadpool(
        _read_text,
        reader,
        reader_lock,
        image_array,
    )

    response_lines: List[OcrLine] = []
    for line_text, line_confidence in recognized_lines:
        if line_text != "":
            response_line = OcrLine(text=line_text, confidence=line_confidence,)
            response_lines.append(response_line)
    full_text = ""
    for response_line in response_lines:
        if full_text != "":
            full_text = full_text + "\n"
        full_text = full_text + response_line.text

    return OcrResponse(
        text=full_text,
        lines=response_lines,
    )


def _read_text(reader: easyocr.Reader, lock: Lock, image: np.ndarray,) -> List[Tuple[str, float]]:
    #hay que no usar el mismo lector a la vez desdelas fiferentes peticiones
    with lock:
        ocr_results = reader.readtext(image, detail=1, paragraph=False,)
    detections: List[Tuple[str, float]] = []
    for ocr_result in ocr_results:
        recognized_text = str(ocr_result[1]).strip()
        confidence = float(ocr_result[2])

        if recognized_text != "":
            detections.append((recognized_text, confidence))
    return detections