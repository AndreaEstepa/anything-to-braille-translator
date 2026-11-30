import os
from io import BytesIO
from pathlib import Path
from io import BytesIO
from unittest.mock import patch

import pytest
from fastapi.testclient import TestClient
from PIL import Image

import main
import ocr_engine

REAL_IMAGE_PATH = Path(__file__).resolve().parent.parent / "resultados" / "WhatsApp Image 2026-11-24 at 18.37.23.jpeg"
EXPECTED_REAL_LINES = [
    "Si surge una situación en tu empresa donde deban decidir quién entra a AWS",
    "estructura que debes proponer basándote en el material:",
    "Debemos usar IAM",
    "No compartas credenciales. Debemos crear entidades específicas:",
]


def real_image_bytes(rotation: int) -> bytes:
    image = Image.open(REAL_IMAGE_PATH).convert("RGB")
    image = image.rotate(rotation, expand=True, fillcolor=(255, 255, 255))
    output = BytesIO()
    image.save(output, format="JPEG", quality=95)
    return output.getvalue()


@pytest.mark.skipif(not REAL_IMAGE_PATH.exists(), reason="falta la foto de prueba en resultados/")
@pytest.mark.parametrize("rotation", [0, 180, 90, 270, 8])
def test_real_image_prints_text(capsys, rotation):
    # la misma foto real normal, boca abajo, de lado e inclinada
    with TestClient(main.app) as client:
        response = client.post(
            "/ocr",
            files={"file": ("foto.jpg", real_image_bytes(rotation), "image/jpeg")},
        )

    assert response.status_code == 200
    text = response.json()["text"]
    print(f"\nTexto detectado (girada {rotation} grados):\n", text)
    lines = text.split("\n")
    assert lines[0] == "IAM"
    for expected_line in EXPECTED_REAL_LINES:
        assert any(line.startswith(expected_line) for line in lines), expected_line


DEFAULT_PHOTOS_DIR = Path(__file__).resolve().parent.parent / "fotos_prueba"
IMAGE_EXTENSIONS = {".jpg", ".jpeg", ".png", ".bmp", ".webp", ".tif", ".tiff"}


def custom_image_paths() -> list[Path]:
    # OCR_FOTOS puede ser una foto o una carpeta; si no se define se usa fotos_prueba/
    raw = os.environ.get("OCR_FOTOS")
    target = Path(raw) if raw else DEFAULT_PHOTOS_DIR
    if not target.exists():
        return []
    if target.is_dir():
        return sorted(p for p in target.iterdir() if p.suffix.lower() in IMAGE_EXTENSIONS)
    return [target]


@pytest.mark.parametrize("image_path", custom_image_paths(), ids=lambda p: p.name)
def test_custom_images_print_text(image_path):
    # solo imprime el texto detectado, no compara contra un texto esperado
    with TestClient(main.app) as client:
        response = client.post(
            "/ocr",
            files={"file": (image_path.name, image_path.read_bytes(), "image/jpeg")},
        )

    assert response.status_code == 200, response.text
    print(f"\n=== {image_path.name} ===\n{response.json()['text']}")


class FakeReader:
    def readtext(self, image, detail, paragraph):
        return [
            ([[0, 0], [1, 0], [1, 1], [0, 1]], " Hola ", 0.98),
            ([[0, 2], [1, 2], [1, 3], [0, 3]], "mundo", 0.91),
        ]


def png_image() -> bytes:
    image = Image.new("RGB", (8, 8), "white")
    output = BytesIO()
    image.save(output, format="PNG")
    return output.getvalue()


def test_ocr_returns_text_and_confidence_lines():
    with patch.object(main, "create_reader", return_value=FakeReader()):
        with TestClient(main.app) as client:
            response = client.post(
                "/ocr",
                files={"file": ("sample.png", png_image(), "image/png")},
            )

    assert response.status_code == 200
    assert response.json() == {
        "text": "Hola\nmundo",
        "lines": [
            {"text": "Hola", "confidence": 0.98},
            {"text": "mundo", "confidence": 0.91},
        ],
    }


def test_ocr_rejects_non_image_upload():
    with patch.object(main, "create_reader", return_value=FakeReader()):
        with TestClient(main.app) as client:
            response = client.post(
                "/ocr",
                files={"file": ("sample.txt", b"not an image", "text/plain")},
            )

    assert response.status_code == 400


def test_ocr_rejects_oversized_upload():
    with (
        patch.object(main, "MAX_IMAGE_BYTES", 4),
        patch.object(main, "create_reader", return_value=FakeReader()),
    ):
        with TestClient(main.app) as client:
            response = client.post(
                "/ocr",
                files={"file": ("sample.png", b"12345", "image/png")},
            )

    assert response.status_code == 413


def test_ocr_rejects_image_over_pixel_limit():
    with (
        patch.object(ocr_engine, "MAX_IMAGE_PIXELS", 10),
        patch.object(main, "create_reader", return_value=FakeReader()),
    ):
        with TestClient(main.app) as client:
            response = client.post(
                "/ocr",
                files={"file": ("sample.png", png_image(), "image/png")},
            )

    assert response.status_code == 413


def test_ocr_uses_configured_languages(monkeypatch):
    monkeypatch.setenv("A2B_OCR_LANGUAGES", "es, en")
    with patch.object(main, "create_reader", return_value=FakeReader()) as create_reader:
        with TestClient(main.app) as client:
            response = client.get("/health")

    assert response.status_code == 200
    assert response.json()["languages"] == ["es", "en"]
    create_reader.assert_called_once_with(["es", "en"])


def test_ocr_rejects_empty_language_code(monkeypatch):
    monkeypatch.setenv("A2B_OCR_LANGUAGES", "es,,en")
    with patch.object(main, "create_reader", return_value=FakeReader()):
        with pytest.raises(ValueError, match="A2B_OCR_LANGUAGES"):
            with TestClient(main.app):
                pass


def box(left, top, right, bottom):
    return [[left, top], [right, top], [right, bottom], [left, bottom]]


def test_group_into_lines_joins_fragments_of_tilted_lines():
    # dos líneas inclinadas cuyos trozos llegan desordenados, como en una foto
    detections = [
        (box(300, 80, 600, 120), "deban decidir", 0.9),
        (box(0, 100, 290, 140), "Si surge una situación", 0.9),
        (box(0, 160, 280, 200), "estructura que debes", 0.8),
        (box(290, 140, 560, 180), "proponer.", 0.8),
        (box(570, 130, 600, 165), ".", 0.5),
    ]

    lines = ocr_engine.group_into_lines(detections)

    assert [text for text, _ in lines] == [
        "Si surge una situación deban decidir",
        "estructura que debes proponer..",
    ]


class RotationAwareReader:
    # solo "lee" bien el texto cuando la imagen está boca abajo
    def __init__(self):
        self.calls = 0

    def readtext(self, image, detail, paragraph):
        self.calls = self.calls + 1
        if image[0, 0, 0] == 0:
            return [(box(0, 0, 10, 2), "texto correcto", 0.95)]
        return [(box(0, 0, 10, 2), "s0p6qJ", 0.05)]


def test_upside_down_image_is_rotated_before_reading():
    image = Image.new("RGB", (40, 20), "white")
    image.putpixel((39, 19), (0, 0, 0))  # al girar 180 grados queda en (0, 0)
    reader = RotationAwareReader()

    lines = ocr_engine.read_text(reader, ocr_engine.Lock(), image)

    assert lines == [("texto correcto", 0.95)]
    assert reader.calls == 2


@pytest.mark.parametrize("text, expected", [
    ("Consola web 0 código", "Consola web o código"),
    ("persona 0 aplicación. Na", "persona o aplicación. Na"),
    ("Pasos 1 0 2", "Pasos 1 0 2"),
    ("El Por qu6\" 0", "El Por qu6\" 0"),
    ("temperatura 0 grados", "temperatura o grados"),
])
def test_isolated_zero_between_words_becomes_o(text, expected):
    assert ocr_engine.fix_isolated_zero(text) == expected


def striped_page() -> Image.Image:
    # una "página" con líneas de texto horizontales hechas de trozos negros
    image = Image.new("RGB", (400, 300), "white")
    for top in range(20, 280, 30):
        for left in range(20, 380, 40):
            for x in range(left, left + 30):
                for y in range(top, top + 10):
                    image.putpixel((x, y), (0, 0, 0))
    return image


def test_horizontal_text_keeps_normal_orientation_order():
    assert ocr_engine.orientations_to_try(striped_page()) == ocr_engine.ORIENTATIONS


def test_sideways_text_tries_90_and_270_first():
    sideways = striped_page().rotate(90, expand=True)
    assert ocr_engine.orientations_to_try(sideways) == ocr_engine.SIDEWAYS_ORIENTATIONS


class SidewaysReader:
    # solo "lee" bien el texto cuando ya está girado a horizontal
    def __init__(self):
        self.orientations_seen = 0

    def readtext(self, image, detail, paragraph):
        self.orientations_seen = self.orientations_seen + 1
        if image.shape[1] > image.shape[0]:
            return [(box(0, 0, 10, 2), "texto de lado", 0.9)]
        return [(box(0, 0, 10, 2), "xx", 0.1)]


def test_sideways_image_needs_a_single_ocr_pass():
    sideways = striped_page().rotate(90, expand=True)
    reader = SidewaysReader()

    lines = ocr_engine.read_text(reader, ocr_engine.Lock(), sideways)

    assert lines == [("texto de lado", 0.9)]
    assert reader.orientations_seen == 1


# --- conexión con el ESP32 por WebSocket ---

from device_hub import MAX_MESSAGE_BYTES, split_text


def test_split_text_keeps_short_text_in_one_message():
    assert split_text("Hola\nmundo") == ["Hola\nmundo"]


def test_split_text_never_exceeds_the_firmware_limit():
    text = "\n".join(["línea número %d con tildes áéíóú ñ" % i for i in range(200)])
    text += "\n" + "palabra" * 400 + "\n" + "ñ" * 900
    chunks = split_text(text)
    assert len(chunks) > 1
    assert all(len(chunk.encode("utf-8")) <= MAX_MESSAGE_BYTES for chunk in chunks)
    # no se pierde ningún carácter (los cortes solo quitan espacios y saltos)
    assert "".join(chunks).replace("\n", "").replace(" ", "") == text.replace("\n", "").replace(" ", "")


def test_split_text_ignores_empty_text():
    assert split_text("  \n \r\n") == []


def test_send_without_devices_reports_zero():
    with patch.object(main, "create_reader", return_value=FakeReader()):
        with TestClient(main.app) as client:
            response = client.post("/send", json={"text": "hola"})
    assert response.status_code == 200
    assert response.json() == {"sent_to": 0}


def test_send_rejects_empty_text():
    with patch.object(main, "create_reader", return_value=FakeReader()):
        with TestClient(main.app) as client:
            response = client.post("/send", json={"text": "   "})
    assert response.status_code == 400


def test_connected_device_receives_text_and_reports_status():
    with patch.object(main, "create_reader", return_value=FakeReader()):
        with TestClient(main.app) as client:
            with client.websocket_connect("/ws") as device:
                assert client.get("/devices").json()["connected"] == 1
                response = client.post("/send", json={"text": "Ñandú"})
                assert response.json() == {"sent_to": 1}
                assert device.receive_text() == "Ñandú"
                device.send_text("BUSY")
                device.send_text("READY")
            # al cerrar la conexión deja de contar
            assert client.get("/devices").json()["connected"] == 0


def test_long_text_is_sent_in_chunks_when_device_is_ready():
    long_text = "\n".join(["x" * 600] * 3)
    with patch.object(main, "create_reader", return_value=FakeReader()):
        with TestClient(main.app) as client:
            with client.websocket_connect("/ws") as device:
                client.post("/send", json={"text": long_text})
                received = [device.receive_text()]
                # el siguiente trozo solo llega cuando el ESP32 dice que está libre
                assert client.get("/devices").json()["devices"][0]["pending_messages"] == 2
                for _ in range(2):
                    device.send_text("READY")
                    received.append(device.receive_text())
    assert received == ["x" * 600] * 3


def test_ocr_send_reads_image_and_forwards_text():
    with patch.object(main, "create_reader", return_value=FakeReader()):
        with TestClient(main.app) as client:
            with client.websocket_connect("/ws") as device:
                response = client.post("/ocr/send", files={"file": ("foto.png", png_image(), "image/png")})
                assert response.status_code == 200
                body = response.json()
                assert body["sent_to"] == 1
                assert device.receive_text() == body["text"]


def test_index_page_is_served():
    with patch.object(main, "create_reader", return_value=FakeReader()):
        with TestClient(main.app) as client:
            response = client.get("/")
    assert response.status_code == 200
    assert "Anything to Braille" in response.text


def test_devices_report_the_board_address():
    with patch.object(main, "create_reader", return_value=FakeReader()):
        with TestClient(main.app) as client:
            with client.websocket_connect("/ws"):
                device = client.get("/devices").json()["devices"][0]
    # TestClient se presenta como "testclient"; un ESP32 real da su IP
    assert device["address"] == "testclient"


# --- anuncio por mDNS (el ESP32 encuentra el PC sin IP fija) ---

import asyncio

import discovery


def test_service_name_is_valid_for_mdns():
    name = discovery.service_name()
    assert name.startswith("A2B ")
    assert name.endswith("." + discovery.SERVICE_TYPE)


def test_local_ip_is_a_lan_address_or_none():
    ip = discovery.get_local_ip()
    assert ip is None or (ip.count(".") == 3 and not ip.startswith("127."))


def test_announced_service_can_be_found_like_the_esp32_does():
    zeroconf = pytest.importorskip("zeroconf")
    from zeroconf.asyncio import AsyncServiceInfo, AsyncZeroconf

    if discovery.get_local_ip() is None:
        pytest.skip("sin red local")

    async def scenario():
        # nombre propio para no confundirlo con un servidor real en marcha
        name = f"A2B test-{os.getpid()}.{discovery.SERVICE_TYPE}"
        announcer = discovery.Announcer(port=8123, name=name)
        await announcer.start()
        try:
            # otro cliente mDNS pregunta por el servicio, como ServerDiscovery.cpp
            browser = AsyncZeroconf(ip_version=zeroconf.IPVersion.V4Only)
            try:
                info = AsyncServiceInfo(discovery.SERVICE_TYPE, name)
                assert await info.async_request(browser.zeroconf, 3000)
                return info
            finally:
                await browser.async_close()
        finally:
            await announcer.stop()

    info = asyncio.run(scenario())
    assert info.port == 8123
    assert info.parsed_addresses() == [discovery.get_local_ip()]
    assert info.properties[b"path"] == b"/ws"


def test_network_fingerprint_includes_interface_of_local_ip():
    pytest.importorskip("ifaddr")
    ip, interface, carrier_changes = discovery.network_fingerprint()
    if ip is None:
        pytest.skip("sin red local")
    assert interface is not None
    assert carrier_changes >= 0


def test_big_photos_are_reduced_before_ocr():
    image = Image.new("RGB", (4000, 3000), "white")
    output = BytesIO()
    image.save(output, format="JPEG")
    decoded = ocr_engine.decode_image(output.getvalue())
    assert max(decoded.size) == ocr_engine.MAX_OCR_SIDE
    assert decoded.size == (1600, 1200)


def test_reconnecting_board_replaces_its_dead_connection():
    # un ESP32 que se reinicia vuelve con la misma IP sin cerrar la conexión vieja
    with patch.object(main, "create_reader", return_value=FakeReader()):
        with TestClient(main.app) as client:
            with client.websocket_connect("/ws"):
                with client.websocket_connect("/ws") as new_connection:
                    assert client.get("/devices").json()["connected"] == 1
                    client.post("/send", json={"text": "hola"})
                    assert new_connection.receive_text() == "hola"
