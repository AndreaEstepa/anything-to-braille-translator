# Anything to Braille Translator
The translator component's `JSONSerializer` serializes Braille cell patterns as
a JSON array of integers (for example, `[1,3,255]`). The caller provides the
output buffer; its capacity includes space for the terminating null character.
If the buffer is too small, the result reports the required capacity and leaves
the output unchanged.

## OCR local service

Directory `ocr_service/` contains an API OCR based in EasyOCR. default supported languages: spaninsh, english. The first boot downloads the model files; subsequent boots reuse them from the local cache. OCR runs on the computer's CPU, not on the ESP32.

In Windows, in `ocr_service/`:

```powershell
py -3.13 -m venv .venv
.\.venv\Scripts\python.exe -m pip install -r requirements.txt
.\.venv\Scripts\python.exe -m uvicorn main:app --host 0.0.0.0 --port 8000
```

The endpoint `POST http://localhost:8000/ocr` receives a multipart image multipart in the field `file`. JSON response includes `text` recognized and `lines` with the confidence. `GET /health` active languages. Images
from 10 MiB and 25 megapíxeles.

```powershell
curl.exe -F "file=@C:\ruta\imagen.jpg" http://localhost:8000/ocr
```

For selecting the languages:

```powershell
$env:A2B_OCR_LANGUAGES = "es,en"
```

tests exceution:

```powershell
.\.venv\Scripts\python.exe -m pip install -r requirements-dev.txt
.\.venv\Scripts\python.exe -m pytest
```

## Repository structure
- `a2b/` is the ESP-IDF project; run `idf.py` from this directory.
- `a2b/components/translator/` contains the text-to-Braille translator.
- `a2b/components/wifi_sta/` and `a2b/components/access_point/` contain the
  Wi-Fi station and access-point/web-portal components.
- `a2b/components/ota_handler/` contains the OTA update component. OTA is not
  started automatically because the repository does not yet have a real
  firmware URL configured.
- `a2b/storage/` contains the web portal's `index.html` asset.
- `a2b/partitions.csv` defines the OTA and SPIFFS partitions.
- `docs/` contains project documentation and archived legacy files.

The firmware loads Wi-Fi credentials from SPIFFS, connects in station mode
when credentials are available, and starts the access point and web portal
otherwise. It also runs the translator through the serial console. The SPIFFS
image is built into the firmware project.

## Component layout

- `core/`: shared value types such as `BrailleCell`
- `encoding/`: text encoding interfaces and implementations
- `translation/`: Braille translation interface and translators
- `serialization/`: output serialization interfaces and implementations
- `hardware/`: display actuator interface

## Basic translator v1
`BasicBrailleTranslator` currently maps:
- ASCII letters `a`-`z` and `A`-`Z`; uppercase letters get a capital indicator.
- ASCII digits `0`-`9`; a number indicator is emitted at the start of each
  uninterrupted run of digits.
- Space and the punctuation characters `, ; : . ! ? ' - ( ) " /`.
- Existing Braille Unicode patterns from `U+2800` through `U+28FF`, copied as
  cell patterns.

Other characters, including accented letters, tabs, and line breaks, are
reported as unsupported. This is a cell-by-cell mapping without contractions.
The JSON output contains decimal cell-pattern values, not Braille Unicode.

The firmware reads one line at a time from the ESP-IDF standard console
(typically the serial monitor), with a maximum of 128 UTF-8 bytes per line.
Each supported line is translated and its JSON cell patterns are printed to
the log.

## Simulate without a physical board
1. Build the ESP-IDF project with `idf.py build`.
2. Open the `a2b` folder in VS Code and install the Wokwi extension if needed.
3. Run **Wokwi: Start Simulator** from the Command Palette.
4. In Wokwi's Serial Monitor, enter a line such as `hola`; the firmware should
   print `[19,21,7,1]`.

The simulator configuration uses `build/flasher_args.json` so the ESP32 target,
bootloader, and partition table match the project's ESP-IDF build.
