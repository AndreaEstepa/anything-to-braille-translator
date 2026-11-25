"""Conexión WebSocket con los ESP32 (sustituye a Pc_host/host_WS.py).

El ESP32 se conecta como cliente a ``ws://<PC>:8000/ws``. El PC le manda el
texto que hay que mostrar en braille y el ESP32 contesta con su estado:
``BUSY`` cuando empieza a mostrar un texto y ``READY`` cuando termina.

El firmware acepta mensajes de como mucho 1024 bytes y solo guarda unos pocos
en su cola, así que un texto largo se parte en trozos y cada trozo se manda
cuando el ESP32 avisa de que ha terminado con el anterior.
"""

import asyncio
from collections import deque
from dataclasses import dataclass, field
from typing import Deque, Dict, List

from fastapi import WebSocket

# tiene que coincidir con kMaxMessageBytes en a2b/main/app_main.cpp
MAX_MESSAGE_BYTES = 1024

STATUS_READY = "READY"
STATUS_BUSY = "BUSY"
# se le ha mandado un trozo y todavía no ha contestado
STATUS_SENT = "SENT"


def _split_long_line(line: str, max_bytes: int) -> List[str]:
    #una línea que no cabe en un mensaje se parte por palabras y, si una
    #palabra sola tampoco cabe, por caracteres (nunca a mitad de un carácter)
    pieces: List[str] = []
    current = ""
    for word in line.split(" "):
        candidate = word if current == "" else current + " " + word
        if len(candidate.encode("utf-8")) <= max_bytes:
            current = candidate
            continue
        if current != "":
            pieces.append(current)
            current = ""
        while len(word.encode("utf-8")) > max_bytes:
            cut = len(word)
            while len(word[:cut].encode("utf-8")) > max_bytes:
                cut -= 1
            pieces.append(word[:cut])
            word = word[cut:]
        current = word
    if current != "":
        pieces.append(current)
    return pieces


def split_text(text: str, max_bytes: int = MAX_MESSAGE_BYTES) -> List[str]:
    #parte el texto en mensajes de max_bytes como mucho, intentando no cortar
    #las líneas; las líneas de un mismo mensaje se unen con "\n"
    chunks: List[str] = []
    current = ""
    for line in text.split("\n"):
        line = line.rstrip("\r")
        candidate = line if current == "" else current + "\n" + line
        if len(candidate.encode("utf-8")) <= max_bytes:
            current = candidate
            continue
        if current != "":
            chunks.append(current)
            current = ""
        if len(line.encode("utf-8")) <= max_bytes:
            current = line
        else:
            pieces = _split_long_line(line, max_bytes)
            chunks.extend(pieces[:-1])
            current = pieces[-1] if pieces else ""
    if current.strip() != "":
        chunks.append(current)
    return [chunk for chunk in chunks if chunk.strip() != ""]


@dataclass
class Device:
    websocket: WebSocket
    #IP del ESP32 tal como la ve el servidor
    address: str = "?"
    #al conectarse se supone que está libre
    status: str = STATUS_READY
    pending: Deque[str] = field(default_factory=deque)


class DeviceHub:
    """ESP32 conectados y textos pendientes de mandar a cada uno."""

    def __init__(self) -> None:
        self._devices: Dict[int, Device] = {}
        self._lock = asyncio.Lock()

    async def connect(self, websocket: WebSocket) -> Device:
        await websocket.accept()
        client = websocket.client
        device = Device(websocket, address=client.host if client else "?")
        async with self._lock:
            # un ESP32 que se reinicia vuelve con la misma IP sin haber cerrado
            # la conexión anterior: la vieja está muerta y se descarta
            for old_id, old in list(self._devices.items()):
                if old.address == device.address and device.address != "?":
                    del self._devices[old_id]
                    try:
                        await old.websocket.close()
                    except Exception:
                        pass
            self._devices[id(websocket)] = device
        return device

    async def disconnect(self, device: Device) -> None:
        async with self._lock:
            if self._devices.get(id(device.websocket)) is device:
                del self._devices[id(device.websocket)]

    async def handle_message(self, device: Device, message: str) -> None:
        #el ESP32 avisa de su estado; si queda libre se le manda lo siguiente
        status = message.strip().upper()
        async with self._lock:
            if status == STATUS_READY:
                device.status = STATUS_READY
                await self._flush(device)
            elif status == STATUS_BUSY:
                device.status = STATUS_BUSY

    async def send_text(self, text: str) -> int:
        #encola el texto para todos los ESP32 conectados; devuelve a cuántos
        chunks = split_text(text)
        if not chunks:
            return 0
        async with self._lock:
            devices = list(self._devices.values())
            for device in devices:
                device.pending.extend(chunks)
                await self._flush(device)
        return len(devices)

    async def _flush(self, device: Device) -> None:
        #se llama con el lock cogido
        if device.status != STATUS_READY or not device.pending:
            return
        chunk = device.pending.popleft()
        device.status = STATUS_SENT
        try:
            await device.websocket.send_text(chunk)
        except Exception:
            #la conexión se ha caído; el bucle de /ws lo quitará de la lista
            device.pending.clear()

    def summary(self) -> List[dict]:
        return [
            {"address": device.address, "status": device.status, "pending_messages": len(device.pending)}
            for device in self._devices.values()
        ]
