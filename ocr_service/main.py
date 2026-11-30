"""Servidor del PC: API de OCR, página web para subir fotos y WebSocket con
los ESP32. El OCR está en ocr_engine, los dispositivos en device_hub y el
anuncio mDNS en discovery."""
import os
from contextlib import asynccontextmanager
from pathlib import Path
from threading import Lock
from typing import AsyncIterator, List

from fastapi import FastAPI, File, HTTPException, UploadFile, WebSocket, WebSocketDisconnect
from fastapi.concurrency import run_in_threadpool
from fastapi.responses import FileResponse
from pydantic import BaseModel

from device_hub import DeviceHub
from discovery import Announcer
from ocr_engine import ImageTooLarge, InvalidImage, create_reader, decode_image, get_languages, read_text

# puerto en el que escucha uvicorn (se anuncia por mDNS al ESP32)
SERVER_PORT = int(os.getenv("A2B_PORT", "8000"))

STATIC_DIR = Path(__file__).resolve().parent / "static"
MAX_IMAGE_BYTES = 10 * 1024 * 1024


class OcrLine(BaseModel):
    #texto de una lina y confianza que da el OCR
    text: str
    confidence: float


class OcrResponse(BaseModel):
    #Texto completo y tambien el resultado seprado por lineas
    text: str
    lines: List[OcrLine]


class SendRequest(BaseModel):
    #texto que se quiere mostrar en braille en los ESP32
    text: str


class SendResponse(BaseModel):
    #a cuántos ESP32 se ha mandado (0 si no hay ninguno conectado)
    sent_to: int


class OcrSendResponse(OcrResponse):
    sent_to: int


class DeviceInfo(BaseModel):
    address: str
    status: str
    pending_messages: int


class DevicesResponse(BaseModel):
    connected: int
    devices: List[DeviceInfo]


class HealthResponse(BaseModel):
    #informa de que el servicio está activo y qué idiomas usa
    status: str
    model: str
    languages: List[str]


@asynccontextmanager
async def lifespan(app: FastAPI) -> AsyncIterator[None]:
    #se lee ahora la configuración y preparamos elOCR al arrancar.
    app.state.languages = get_languages()
    app.state.reader = create_reader(app.state.languages)
    app.state.ocr_lock = Lock()
    app.state.hub = DeviceHub()
    #A2B_ANNOUNCE=0 desactiva el anuncio mDNS (por ejemplo en los tests)
    announcer = None
    if os.getenv("A2B_ANNOUNCE", "1") != "0":
        announcer = Announcer(SERVER_PORT)
        try:
            await announcer.start()
        except Exception as error:
            #sin mDNS el servidor sigue funcionando; el ESP32 usará la URI de menuconfig
            print(f"No se pudo anunciar el servidor por mDNS: {error}", flush=True)
            announcer = None
    yield
    if announcer is not None:
        await announcer.stop()
    #ya no se necesita guardar el lector al cerrar la app
    app.state.reader = None

app = FastAPI(title="Anything to Braille OCR", lifespan=lifespan)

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
    return await _recognize_upload(file)


@app.post("/ocr/send", response_model=OcrSendResponse)
async def recognize_and_send(
    file: UploadFile = File(...),
) -> OcrSendResponse:
    #lee la foto y manda el texto a los ESP32 conectados para verlo en braille
    result = await _recognize_upload(file)
    sent_to = await app.state.hub.send_text(result.text)
    return OcrSendResponse(text=result.text, lines=result.lines, sent_to=sent_to)


@app.post("/send", response_model=SendResponse)
async def send_text(request: SendRequest) -> SendResponse:
    #manda un texto ya escrito (o corregido a mano) a los ESP32
    if request.text.strip() == "":
        raise HTTPException(status_code=400, detail="El texto está vacío")
    sent_to = await app.state.hub.send_text(request.text)
    return SendResponse(sent_to=sent_to)


@app.get("/devices", response_model=DevicesResponse)
async def devices() -> DevicesResponse:
    summary = app.state.hub.summary()
    return DevicesResponse(connected=len(summary), devices=summary)


@app.websocket("/ws")
async def device_socket(websocket: WebSocket) -> None:
    #aquí se conecta el ESP32 (CONFIG_A2B_WS_URI en el firmware)
    hub = app.state.hub
    device = await hub.connect(websocket)
    try:
        while True:
            message = await websocket.receive_text()
            await hub.handle_message(device, message)
    except WebSocketDisconnect:
        pass
    finally:
        await hub.disconnect(device)


@app.get("/", include_in_schema=False)
async def index() -> FileResponse:
    #página para hacer o subir la foto desde el móvil o el PC
    return FileResponse(STATIC_DIR / "index.html")


async def _recognize_upload(file: UploadFile) -> OcrResponse:
    #se lee un byte más que el máximo para detectar archivos demasiado grandes
    image_bytes = await file.read(MAX_IMAGE_BYTES + 1)
    if len(image_bytes) > MAX_IMAGE_BYTES:
        raise HTTPException(status_code=413,detail="La imagen supera el límite de tamaño permitido",)
    try:
        image = decode_image(image_bytes)
    except ImageTooLarge as error:
        raise HTTPException(status_code=413, detail=str(error)) from error
    except InvalidImage as error:
        raise HTTPException(status_code=400, detail=str(error)) from error
    reader = app.state.reader
    reader_lock = app.state.ocr_lock

    #la lectura puede tardar, por eso NO NO NO bloqueamos el servidorweb
    recognized_lines = await run_in_threadpool(
        read_text,
        reader,
        reader_lock,
        image,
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
