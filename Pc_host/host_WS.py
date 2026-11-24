
import asyncio
import websockets

async def enviar_comandos(websocket):
    estado = False
    while True:
        await asyncio.sleep(5)
        estado = not estado
        comando = "LED_ON" if estado else "LED_OFF"
        await websocket.send(comando)
        print(f"[PC -> ESP32] Enviado: {comando}")

async def recibir_mensajes(websocket):
    async for mensaje in websocket:
        print(f"[ESP32 -> PC] Recibido: {mensaje}")

async def manejar_cliente(websocket):
    print(f"ESP32 conectado desde {websocket.remote_address}")
    tarea_envio = asyncio.create_task(enviar_comandos(websocket))
    try:
        await recibir_mensajes(websocket)
    except websockets.exceptions.ConnectionClosed:
        print("ESP32 desconectado")
    finally:
        tarea_envio.cancel()

async def main():
    async with websockets.serve(manejar_cliente, "0.0.0.0", 8765):
        print("Servidor WebSocket listo en ws://0.0.0.0:8765")
        await asyncio.Future()

if __name__ == "__main__":
    asyncio.run(main())