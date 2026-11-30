# OCR con fotos giradas o inclinadas: cambios y estado

Última actualización: 2026-11-24. Estado: **funciona; pasan los 21 tests**.

## 1. Problema de partida
Con la foto real (`resultados/WhatsApp Image 2026-11-24 at 18.37.23.jpeg`), EasyOCR reconocía bien los trozos, pero:
1. **Foto inclinada (~3°, con perspectiva)**: el código devolvía cada caja como una línea, en el orden en que EasyOCR las detecta. Las líneas salían troceadas y desordenadas ("decidir", "entra a AWS y qué", "una", "Si surge"...). Se ve en `resultados/salida.txt`, la salida antigua.
2. **Foto a 180°**: EasyOCR devolvía basura ("WVI" en vez de "IAM"), porque no corrige la orientación.
3. **Foto de lado (90°/270°)**: tardaba 21-27 s, porque se probaban antes los giros de 0° y 180°.
4. **La "o" leída como "0"**: "Consola web 0 código".

## 2. Cómo funciona ahora (`main.py`)
Para cada imagen que llega a `POST /ocr`:

1. **EXIF** (`decode_image`): aplica `ImageOps.exif_transpose`, porque el móvil guarda el giro en el EXIF, y devuelve una `PIL.Image` en RGB. Comprueba los límites de 10 MiB y 25 megapíxeles. Si el archivo no es una imagen, responde 400.
2. **Orden de giros** (`orientations_to_try`, `text_is_vertical`): antes del OCR mira si las líneas de texto van en vertical. Compara el mejor perfil de proyección por filas con el mejor por columnas, sobre una miniatura de tinta. Si el texto va en vertical, prueba primero `SIDEWAYS_ORIENTATIONS = (90, 270, 0, 180)`. Si no, `ORIENTATIONS = (0, 180, 90, 270)`. La comprobación cuesta ~0,45 s.
3. **Para cada giro** (`_read_text`):
   - **Enderezado fino** (`estimate_skew_angle` + `deskew_image`): usa el perfil de proyección sobre una miniatura de 800 px. Busca el ángulo en ±15°, primero de grado en grado y luego afinando de 0,1 en 0,1. Solo gira la imagen si el ángulo es de 0,3° o más.
   - **EasyOCR** (`reader.readtext`) con un lock, para que dos peticiones no usen el lector a la vez.
   - **Puntuación** (`score_detections`): confianza media ponderada por el número de caracteres.
   - Se queda con el giro que mejor puntúa. Si uno llega a `GOOD_ORIENTATION_SCORE = 0.6`, deja de probar. En la práctica son 1 o 2 pasadas.
4. **Agrupado en líneas** (`group_into_lines`): enlaza cada trozo con su vecino inmediato a izquierda y derecha (`_nearest_neighbour`, unión de conjuntos). Cada cadena de trozos es una línea. Sus trozos se ordenan por x y las líneas por la y de su primer trozo. La puntuación suelta se pega a la palabra anterior.
   - Una pendiente global **no sirvió**: por la perspectiva, después de enderezar las líneas de arriba siguen inclinadas hacia un lado y las de abajo hacia el otro.
5. **Corrección del "0"** (`fix_isolated_zero`): un "0" suelto con una letra a cada lado pasa a ser "o" ("web 0 código" → "web o código"). Si al lado hay números ("1 0 2") o signos (`qu6" 0`), no lo toca.
6. **Respuesta**: `text`, con las líneas unidas por `\n`, y `lines`, con cada línea y su confianza redondeada a 4 decimales.

Separar la tinta del fondo (`_ink_image`) lo usan tanto el enderezado como la detección de texto vertical. Compara cada píxel con un desenfoque local de 15 px, para aguantar las sombras de la foto.

### Constantes
| Constante | Valor | Para qué |
|---|---|---|
| `ORIENTATIONS` | (0, 180, 90, 270) | Orden normal de giros |
| `SIDEWAYS_ORIENTATIONS` | (90, 270, 0, 180) | Orden si el texto va en vertical |
| `VERTICAL_TEXT_MARGIN` | 1.2 | Cuánto mejor tiene que ser el perfil por columnas para considerar el texto vertical |
| `GOOD_ORIENTATION_SCORE` | 0.6 | Confianza a partir de la cual no se prueban más giros |
| `MAX_SKEW_ANGLE` / `MIN_SKEW_ANGLE` | 15° / 0,3° | Rango del enderezado fino |
| `SKEW_THUMBNAIL_SIZE` | 800 px | Tamaño de la miniatura de tinta |
| `MIN_LINE_OVERLAP` | 0.5 | Solape vertical mínimo, en alturas de letra, para estar en la misma línea |
| `MAX_WORD_GAP` | 3.0 | Hueco horizontal máximo entre trozos, en alturas de letra |

## 3. Resultado con la foto real
Salida actual de `POST /ocr` con la foto original (~5 s). El número es la confianza de cada línea:

```
0.99  IAM
0.90  Si surge una situación en tu empresa donde deban decidir quién entra a AWS Y que
0.93  estructura que debes proponer basándote en el material:
0.66  1 El Objetivo Principal (El Por qu6" 0
0.95  Debemos usar IAM (Identity and Access Management) porque es la herramienta
1.00  controlar:
0.48  Quién accede (Autenticación).
0.80  Qué recursos pueden tocar (Autorización).
0.72  Cómo pueden acceder (Consola web o código)
0.73  2. Pasos de Acción Inmediata 'El 'Qué hacer")
0.78  Ante cualquier requerimiento de acceso, sigue estos pasos lógicos:
0.84  A. Definir las Identidades (Componentes)
0.73  No compartas credenciales. Debemos crear entidades específicas:
0.74  Usuarios IAM: Crear un usuario único para cada persona o aplicación. Na
0.82  Grupos IAM: Para facilitar la gestión, no asignes permisos usuario por us
0.51  Desarrolladores" Auditoría") y mete a los usuarios ahí. Si alguien camk
```

Probada también girada 180°, 90°, 270°, +8°, −6° y +12°: en todos los casos sale el texto completo y en orden. Con algunos giros cambia algún carácter suelto, por ejemplo "Y quê" o "{El".

### Detección de texto vertical con la foto real
| Giro de la foto | Cociente columnas/filas | Giros que prueba primero |
|---|---|---|
| 0°, 180°, +8°, −6° | 0,12 – 0,34 | 0°, 180° |
| 90°, 270°, 98°, 265° | 3 – 8 | 90°, 270° |

El umbral de 1,2 deja mucho margen por los dos lados.

### Tiempos (CPU, en los tests; incluyen cargar el modelo)
| Giro | Antes | Ahora |
|---|---|---|
| 0° | ~5 s | ~6 s |
| 180° | ~11 s | ~11 s |
| 90° | 21-27 s | ~11 s (2 pasadas: prueba 90° y el bueno es 270°) |
| 270° | 21-27 s | ~6 s |
| +8° | — | ~8,5 s |

## 4. Tests (`tests/test_main.py`): 21 de 21 pasan
- **Foto real** (`test_real_image_prints_text`): girada 0°, 180°, 90°, 270° y 8°. Comprueba que la primera línea es "IAM" y que aparecen varias líneas esperadas. Se salta si la foto no existe. Antes usaba una ruta de Windows (`C:\Users\Cyber\Downloads\1000136709.png`).
- **API con FakeReader**: texto y confianza, archivo que no es imagen (400), archivo demasiado grande (413), demasiados píxeles (413), idiomas configurados y código de idioma vacío.
- **Agrupado**: `test_group_into_lines_joins_fragments_of_tilted_lines`.
- **Orientación**: `test_upside_down_image_is_rotated_before_reading`, `test_horizontal_text_keeps_normal_orientation_order`, `test_sideways_text_tries_90_and_270_first` y `test_sideways_image_needs_a_single_ocr_pass`.
- **Corrección del "0"**: `test_isolated_zero_between_words_becomes_o`, con 5 casos. Uno de ellos fija a propósito el límite de "temperatura 0 grados".

Los 16 tests rápidos tardan ~2 s; la suite completa, ~45 s.

## 5. Instalación y pruebas
En Linux (probado con Python 3.14), desde `ocr_service/`:
```
python3 -m venv .venv
.venv/bin/pip install --index-url https://download.pytorch.org/whl/cpu torch torchvision
.venv/bin/pip install -r requirements-dev.txt
.venv/bin/python -m pytest -q tests                    # todo
.venv/bin/python -m pytest -q tests -k "not real_image" # solo los rápidos
```
El índice de PyTorch para CPU evita descargar la versión con CUDA, que pesa mucho más. Los modelos de EasyOCR (`craft_mlt_25k.pth`, `latin_g2.pth`) se guardan en `~/.EasyOCR/model` la primera vez. En Windows, ver el `README.md` del repositorio.

Probar el servidor a mano:
```
.venv/bin/python -m uvicorn main:app --port 8000
curl -F "file=@resultados/WhatsApp Image 2026-11-24 at 18.37.23.jpeg" http://localhost:8000/ocr
```
**Ojo:** antes de probar un cambio, comprueba que no queda un uvicorn viejo en el puerto (`ss -ltnp | grep 8000`). Si queda, el nuevo no arranca y responde el viejo, con el código anterior. Pasó durante estas pruebas.

## 6. Limitaciones conocidas
Vienen del reconocimiento de EasyOCR o de la foto, no del código:
- Las comillas confunden al OCR: "qué" sale como `qu6"` o `4u6`.
- Las palabras pegadas al borde derecho salen cortadas ("Na", "us", "camk"). Probablemente la foto corta el texto ahí.
- Las líneas con estos fallos tienen menos confianza (0,48-0,66).

Vienen del código:
- `fix_isolated_zero` también cambia un cero de verdad escrito entre palabras: "temperatura 0 grados" sale "temperatura o grados".
- Una foto girada 90° hace 2 pasadas si el giro bueno es el 270°, y al revés.

## 7. Mejoras pendientes (opcionales)
- **Marcar las líneas dudosas**: añadir `low_confidence: true` a las líneas por debajo de un umbral, por ejemplo 0,5, para que el ESP32 o la web avisen. No conviene borrarlas: "Quién accede (Autenticación)." tiene 0,48 y está bien leída.
- **Unir palabras partidas con guion al final de línea** ("situa-" + "ción"). En esta foto no pasa.
- **Distinguir 90° de 270° antes del OCR**, para que las fotos de lado hagan siempre 1 pasada.
