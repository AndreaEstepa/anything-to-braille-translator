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
- `a2b/components/braille_display/` contains `GpioLedDisplay`, the 6-LED
  Braille cell driver (implements `DisplayActuator`).
- `a2b/components/wifi_sta/` contains the Wi-Fi station component.
- `a2b/components/access_point/` contains the configuration access point,
  captive portal and web portal.
- `a2b/components/storage/` mounts SPIFFS and reads/saves the Wi-Fi
  credentials (`/spiffs/wifi.conf`).
- `a2b/components/ota_handler/` contains the OTA update component. OTA is not
  started automatically because the repository does not yet have a real
  firmware URL configured.
- `a2b/storage/` contains the web portal's `index.html` asset.
- `a2b/partitions.csv` defines the OTA and SPIFFS partitions.
- `docs/` contains project documentation and archived legacy files.

The firmware loads Wi-Fi credentials from SPIFFS and connects in station mode
when they are available. Otherwise, or if the connection fails, it starts an
open access point named `espXXXX` and a captive portal at `http://192.168.4.1`
where the Wi-Fi network can be configured; the board then restarts and
connects. The serial console translator only starts once the board is
connected. The SPIFFS image is built into the firmware project.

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

The firmware reads one line at a time from the serial console, with a maximum
of 128 UTF-8 bytes per line. Each supported line is translated and its JSON
cell patterns are printed to the log. Then each cell is shown for 2 seconds:
the console prints the source character and its 2x3 dot matrix, and the LEDs
light up the raised dots. Input typed while a sentence is being shown is
discarded.

## LED Braille cell
Each dot is driven by one GPIO through a 220-330 ohm resistor (active high).
The default pins are:
- Dots 1, 2 and 3 (left column): GPIO25, GPIO26 and GPIO27.
- Dots 4, 5 and 6 (right column): GPIO16, GPIO17 and GPIO18.

The pins and the time per cell can be changed with `idf.py menuconfig`, under
**Anything to Braille** > **Braille LED display**. GPIO16 and GPIO17 are used
by PSRAM on WROVER modules; choose other pins there.

## Run on the board
1. From `a2b/`, run `idf.py -p /dev/ttyUSB0 build flash monitor`.
2. Configure the Wi-Fi network from the access point's portal.
3. Once connected, enter a line such as `hola` at the `a2b>` prompt.

`idf.py flash` also rewrites the SPIFFS partition, which erases the saved
Wi-Fi credentials. To update only the firmware and keep them, use
`idf.py -p /dev/ttyUSB0 app-flash monitor`.

## Simulate without a physical board
1. Build the ESP-IDF project with `idf.py build`.
2. Open the `a2b` folder in VS Code and install the Wokwi extension if needed.
3. Run **Wokwi: Start Simulator** from the Command Palette.
4. In Wokwi's Serial Monitor, enter a line such as `hola`; the firmware should
   print `[19,21,7,1]`.

The simulator configuration uses `build/flasher_args.json` so the ESP32 target,
bootloader, and partition table match the project's ESP-IDF build.
