"""Anuncio del servidor en la red local (mDNS / zeroconf).

Así el ESP32 encuentra el PC aunque el DHCP le cambie la IP: el servidor
publica el servicio ``_a2b._tcp`` con su IP actual, el puerto y la ruta del
WebSocket, y el firmware lo busca (a2b/main/ServerDiscovery.cpp). Si la IP del
PC cambia mientras el servidor está en marcha, se vuelve a anunciar.

Al arrancar también se imprime en la terminal la dirección que hay que abrir en
el móvil y un código QR con ella.

Si la interfaz de red se reinicia (p. ej. el Wi-Fi se desconecta y vuelve), el
sistema operativo olvida la suscripción multicast aunque la IP no cambie; por
eso también se vigila el contador ``carrier_changes`` de Linux y, si cambia,
se vuelve a crear el anuncio.
"""

import asyncio
import logging
import re
import socket
from pathlib import Path
from typing import Optional, Tuple

# tiene que coincidir con kServiceType/kProtocol en ServerDiscovery.cpp
SERVICE_TYPE = "_a2b._tcp.local."
WEBSOCKET_PATH = "/ws"
# cada cuánto se comprueba si ha cambiado la red del PC
IP_CHECK_SECONDS = 10

logger = logging.getLogger("uvicorn.error")


def get_local_ip() -> Optional[str]:
    #IP del PC en la red local: la de la interfaz por la que sale el tráfico.
    #connect() en UDP no envía nada, solo elige la ruta
    with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as probe:
        try:
            probe.connect(("10.255.255.255", 1))
            ip = probe.getsockname()[0]
        except OSError:
            return None
    if ip.startswith("127.") or ip == "0.0.0.0":
        return None
    return ip


def interface_of(ip: str) -> Optional[str]:
    #nombre de la interfaz que tiene esa IP (p. ej. "wlan0")
    try:
        import ifaddr
    except ImportError:
        return None
    for adapter in ifaddr.get_adapters():
        for address in adapter.ips:
            if address.ip == ip:
                return adapter.nice_name
    return None


def network_fingerprint() -> Tuple[Optional[str], Optional[str], int]:
    #(IP, interfaz, veces que se ha caído el enlace): si cambia cualquiera de
    #las tres hay que volver a anunciar el servicio
    ip = get_local_ip()
    interface = interface_of(ip) if ip else None
    carrier_changes = 0
    if interface:
        counter = Path("/sys/class/net") / interface / "carrier_changes"
        try:
            carrier_changes = int(counter.read_text().strip())
        except (OSError, ValueError):
            pass
    return ip, interface, carrier_changes


def web_url(ip: str, port: int) -> str:
    return f"http://{ip}:{port}/"


def service_name() -> str:
    #nombre visible del servicio, p. ej. "A2B mi-pc._a2b._tcp.local."
    host = re.sub(r"[^A-Za-z0-9-]", "-", socket.gethostname().split(".")[0]) or "pc"
    return f"A2B {host}.{SERVICE_TYPE}"


def print_banner(url: str) -> None:
    #dirección para el móvil y un QR en la terminal (si segno está instalado)
    print(f"\n  Abre en el móvil (misma red Wi-Fi): {url}\n", flush=True)
    try:
        import segno
    except ImportError:
        return
    segno.make(url, error="l").terminal(compact=True)
    print(flush=True)


class Announcer:
    """Publica el servicio por mDNS y lo rehace si cambia la red."""

    def __init__(self, port: int, name: Optional[str] = None) -> None:
        self.port = port
        self.name = name or service_name()
        self.ip: Optional[str] = None
        self._fingerprint: Optional[tuple] = None
        self._zeroconf = None
        self._info = None
        self._task: Optional[asyncio.Task] = None

    def _service_info(self, ip: str):
        from zeroconf.asyncio import AsyncServiceInfo

        host = self.name.split(".")[0].replace(" ", "-").lower()
        return AsyncServiceInfo(
            SERVICE_TYPE,
            self.name,
            addresses=[socket.inet_aton(ip)],
            port=self.port,
            properties={"path": WEBSOCKET_PATH},
            server=f"{host}.local.",
        )

    async def start(self) -> None:
        await self._restart(network_fingerprint())
        self._task = asyncio.create_task(self._watch_network())

    async def _close(self) -> None:
        if self._zeroconf is None:
            return
        if self._info is not None:
            await self._zeroconf.async_unregister_service(self._info)
        await self._zeroconf.async_close()
        self._zeroconf = None
        self._info = None

    async def _restart(self, fingerprint: tuple) -> None:
        #se crea un zeroconf nuevo (sockets y suscripción multicast nuevos)
        #ligado solo a la IP de la red local
        from zeroconf import IPVersion
        from zeroconf.asyncio import AsyncZeroconf

        await self._close()
        self._fingerprint = fingerprint
        ip = fingerprint[0]
        changed_ip = ip != self.ip
        self.ip = ip
        if ip is None:
            logger.warning("Sin red local: el servidor no se puede anunciar por mDNS")
            return
        self._zeroconf = AsyncZeroconf(interfaces=[ip], ip_version=IPVersion.V4Only)
        self._info = self._service_info(ip)
        await self._zeroconf.async_register_service(self._info, allow_name_change=True)
        logger.info("Anunciado por mDNS como %s en %s:%d (%s)", SERVICE_TYPE, ip, self.port, fingerprint[1] or "?")
        if changed_ip:
            print_banner(web_url(ip, self.port))

    async def _watch_network(self) -> None:
        while True:
            await asyncio.sleep(IP_CHECK_SECONDS)
            try:
                fingerprint = network_fingerprint()
                if fingerprint != self._fingerprint:
                    logger.info("La red ha cambiado; se vuelve a anunciar el servidor")
                    await self._restart(fingerprint)
            except Exception:
                logger.exception("Error al actualizar el anuncio mDNS")

    async def stop(self) -> None:
        if self._task is not None:
            self._task.cancel()
        await self._close()
