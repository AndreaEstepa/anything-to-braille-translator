from io import BytesIO
from unittest.mock import patch

import pytest
from fastapi.testclient import TestClient
from PIL import Image
import main 

from pathlib import Path
from unittest.mock import patch


def test_real_image_prints_text(capsys):
    image_path = Path(r"C:\Users\Cyber\Downloads\1000136709.png")
    image_bytes = image_path.read_bytes()

    with (
        patch.object(main, "MAX_IMAGE_BYTES", 20 * 1024 * 1024),
        patch.object(main, "MAX_IMAGE_PIXELS", 25_000_000),
        TestClient(main.app) as client,
    ):
        response = client.post(
            "/ocr",
            files={"file": (image_path.name, image_bytes, "image/png")},
        )

    assert response.status_code == 200
    text = response.json()["text"]
    print("\nTexto detectado:\n", text)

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
                files={"file": ("C:/Users/Cyber/Downloads/1000136709.png", png_image(), "image/png")},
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
        patch.object(main, "MAX_IMAGE_PIXELS", 10),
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
