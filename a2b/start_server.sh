#!/usr/bin/env bash
# Arranca el servidor del PC (ocr_service): OCR + página web + WebSocket con el ESP32.
#
#   ./start_server.sh            puerto 8000
#   A2B_PORT=8080 ./start_server.sh
#
# Si no existe el entorno de Python (ocr_service/.venv), lo crea e instala
# las dependencias (la primera vez tarda unos minutos). Ctrl+C para pararlo.
set -euo pipefail

SERVICE_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/../ocr_service" && pwd)"
PORT="${A2B_PORT:-8000}"
cd "$SERVICE_DIR"

if [[ ! -x .venv/bin/python ]]; then
    echo "Creando el entorno de Python en $SERVICE_DIR/.venv ..."
    python3 -m venv .venv
    .venv/bin/pip install --upgrade pip
    .venv/bin/pip install --index-url https://download.pytorch.org/whl/cpu torch torchvision
    .venv/bin/pip install -r requirements.txt
fi

if ss -ltn 2>/dev/null | grep -q ":$PORT "; then
    echo "El puerto $PORT ya está en uso (¿el servidor ya está arrancado?)." >&2
    echo "Para ver quién lo usa: ss -ltnp | grep :$PORT" >&2
    exit 1
fi

export A2B_PORT="$PORT"
exec .venv/bin/python -m uvicorn main:app --host 0.0.0.0 --port "$PORT"
