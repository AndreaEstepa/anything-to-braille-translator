# Anything to Braille Translator
The translator component's `JSONSerializer` serializes Braille cell patterns as
a JSON array of integers (for example, `[1,3,255]`). The caller provides the
output buffer; its capacity includes space for the terminating null character.
If the buffer is too small, the result reports the required capacity and leaves
the output unchanged.

## Repository structure
- `a2b/` is the ESP-IDF project; run `idf.py` from this directory.
- `a2b/components/translator/` contains the text-to-Braille translator.
- `a2b/components/braille_display/` contains `GpioLedDisplay`, the 6-LED
  Braille cell driver (implements `DisplayActuator`).
- `a2b/components/servo_display/` contains `ServoCellDisplay`, the 2-servo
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
- `ocr_service/` is the PC server: OCR (EasyOCR) plus the WebSocket that
  sends the recognized text to the ESP32.
- `docs/` contains project documentation and archived legacy files
  (`docs/legacy/Pc_host/host_WS.py` is the old WebSocket test server).

The firmware loads Wi-Fi credentials from SPIFFS and connects in station mode
when they are available. Otherwise, or if the connection fails, it starts an
open access point named `espXXXX` and a captive portal at `http://192.168.4.1`
where the Wi-Fi network can be configured; the board then restarts and
connects. Once connected, the board shows in Braille both the lines typed in
the serial console and the texts received from the PC server by WebSocket. The SPIFFS image is built into the firmware project.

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
- Spanish letters `á é í ó ú ü ñ` and their uppercase forms.
- Space and the punctuation characters `, ; : . ! ? ' - ( ) " /`.
- Line breaks (`\r`, `\n`, `\r\n`) as an empty cell.
- Existing Braille Unicode patterns from `U+2800` through `U+28FF`, copied as
  cell patterns.

Other characters (for example `¿ ¡ €` or tabs) are reported as unsupported.
`BasicBrailleTranslator(true)` skips them instead and reports how many were
skipped; the firmware uses this mode because OCR text often contains them. This is a cell-by-cell mapping without contractions.
The JSON output contains decimal cell-pattern values, not Braille Unicode.

The firmware reads one line at a time from the serial console, with a maximum
of 128 UTF-8 bytes per line, and texts of up to 1024 UTF-8 bytes from the
WebSocket. Both go through the same queue. Each supported line is translated and its JSON
cell patterns are printed to the log. Then each cell is shown for 2 seconds:
the console prints the source character and its 2x3 dot matrix, and the LEDs
light up the raised dots. Input typed while a sentence is being shown is
discarded.

## OCR and WebSocket (PC server)
The OCR runs on the PC's CPU, not on the ESP32. `ocr_service/` is a FastAPI
server that reads the text in a photo and sends it to the connected ESP32:

```
phone/PC browser --photo--> PC server (OCR) --WebSocket--> ESP32 --> LEDs/OLED
```

Linux, from `ocr_service/`:

```
python3 -m venv .venv
.venv/bin/pip install --index-url https://download.pytorch.org/whl/cpu torch torchvision
.venv/bin/pip install -r requirements.txt
.venv/bin/python -m uvicorn main:app --host 0.0.0.0 --port 8000
```

Windows, from `ocr_service/`:

```powershell
py -3.13 -m venv .venv
.\.venv\Scripts\python.exe -m pip install -r requirements.txt
.\.venv\Scripts\python.exe -m uvicorn main:app --host 0.0.0.0 --port 8000
```

The first start downloads the EasyOCR models; later starts reuse them. At
startup the server prints the address to open on the phone and a QR code with
it. Open it from the phone or the PC and take or choose a photo: it is sent
automatically. The page shrinks the photo to 1600 px (JPEG) before uploading
it, so a 3-5 MB phone photo becomes ~300 KB; the server also limits images to
1600 px before the OCR (`MAX_OCR_SIDE`). A photo takes ~4-5 s on the PC's CPU
(a 12 MP photo without shrinking took 11 s). Smaller sizes are faster but read
worse (1280 px: ~3.7 s, but one of the test photos lost ~16 % of the text). The recognized text can be corrected and sent
again.

Endpoints:
- `GET /`: web page to upload a photo and send text.
- `POST /ocr`: multipart image in the field `file`; returns `text` and `lines`
  with their confidence. Limits: 10 MiB and 25 megapixels.
- `POST /ocr/send`: same as `/ocr`, and also sends the text to the ESP32
  (`sent_to` = number of boards that got it).
- `POST /send`: JSON `{"text": "..."}`; sends a text without OCR.
- `GET /devices`: connected boards (IP and status).
- `GET /health`: active OCR languages (`A2B_OCR_LANGUAGES`, default `es,en`).
- `WS /ws`: the ESP32 connects here.

### No fixed IPs needed (mDNS)
The PC and ESP32 IPs can change with DHCP:
- The server announces itself on the local network as the mDNS service
  `_a2b._tcp` with its current IP, port and WebSocket path, and announces itself
  again if its IP changes (checked every 30 s). `A2B_PORT` (default 8000) must
  match uvicorn's port; `A2B_ANNOUNCE=0` disables the announcement.
- The ESP32 looks for that service when it connects to Wi-Fi, and again when
  the connection is lost for more than 20 s. If it is not found it tries
  `CONFIG_A2B_WS_URI` (menuconfig, **Anything to Braille**; default
  `ws://192.168.1.176:8000/ws`). The board itself answers as `a2b.local`.
- Once connected, the OLED idle screen shows the PC's IP and port to open on
  the phone; the web page shows the IP of each connected board.

The PC's firewall must allow the ESP32 and the phone in. With UFW (only for
the local network):

```
sudo ufw allow in on wlan0 from 192.168.0.0/24 to any port 5353 proto udp
sudo ufw allow in on wlan0 from 192.168.0.0/24 to any port 8000 proto tcp
```

If the server stops or restarts, the board notices it (clean close, or no
answer to its pings within 12 s) and looks for it again. A board that is reset
reconnects with the same IP and the server drops its old, dead connection.

mDNS uses multicast, which some networks (e.g. eduroam) block; there, use a
phone hotspot or set the URI in menuconfig. To check the announcement from
Linux: `avahi-browse -rt _a2b._tcp`.

The ESP32 replies `BUSY` when it starts showing a text
and `READY` when it finishes. Texts longer than 1024 bytes are split by the
server and each part is sent when the board replies `READY`.

Tests (`ocr_service/tests/`):

```
.venv/bin/pip install -r requirements-dev.txt
.venv/bin/python -m pytest -q tests                     # all (~1 min)
.venv/bin/python -m pytest -q tests -k "not real_image" # fast ones
```

More details on the OCR (rotation, skew, line grouping):
`ocr_service/resultados/CAMBIOS_OCR_ROTACION.md`.

## Serial monitor over Wi-Fi
The board can run on batteries and still be monitored from the PC once both are
on the same Wi-Fi. The firmware mirrors its console (logs and the Braille
output) to a TCP server on port 3333 (`CONFIG_A2B_REMOTE_CONSOLE_PORT`) and
accepts typed lines, exactly like the serial `a2b>` prompt:

```
idf.py -p socket://a2b.local:3333 monitor     # from a2b/, same as over USB
nc a2b.local 3333                             # without ESP-IDF
```

- `a2b.local` is the board's mDNS name (no need to know its IP); the monitor is
  also announced as `_a2b-monitor._tcp`.
- On connect, the last 8 KB of output are replayed (boot, Wi-Fi, server).
- One client at a time: a new connection replaces the previous one.
- The serial port keeps working as before when USB is connected.
- A crash (panic) cannot be seen over Wi-Fi, and flashing still needs USB
  (or OTA).

## LED Braille cell
Each dot is driven by one GPIO through a 220-330 ohm resistor (active high).
The default pins are:
- Dots 1, 2 and 3 (left column): GPIO25, GPIO26 and GPIO27.
- Dots 4, 5 and 6 (right column): GPIO16, GPIO17 and GPIO18.

The pins and the time per cell can be changed with `idf.py menuconfig`, under
**Anything to Braille** > **Braille LED display**. GPIO16 and GPIO17 are used
by PSRAM on WROVER modules; choose other pins there.

## Servo Braille cell
The physical cell uses two 180-degree servos, one per column, each turning
a printed wheel:
- Dots 1, 2 and 3 (left column): GPIO19.
- Dots 4, 5 and 6 (right column): GPIO23.

Each column has 8 combinations. The top dot counts 1, the middle one 2 and
the bottom one 4, and the sum selects the sector of the wheel. The sectors
are 22 degrees apart: `0` (no dots) is 0 degrees and `7` (all three) is 154
degrees. Sector `4` (88 degrees) has a mark to check the calibration.

The right wheel is mounted the other way round, so it turns in the opposite
direction: `0` is 154 degrees and `7` is 0 degrees. To
change which wheel is mirrored, edit `initServos()` in
`a2b/main/Displays.cpp`. The servos show the same character as the LEDs and
go back to sector `0` at the end of the text.

Power the servos from a separate 5 V supply and connect its ground to the
ESP32 ground. The pins and the pulse range (500-2126 us by default) can be
changed under **Anything to Braille** > **Braille servo cell**.

## Texts from ThingsBoard
The board also shows the shared attribute `frase` of its ThingsBoard device:
1. Open the device in ThingsBoard and go to **Attributes** >
   **Shared attributes**.
2. Add or edit `frase` (string) with the text to show.

The board waits for changes over HTTPS, so the text is shown as soon as it
is saved, even if the board was sleeping. The value it already has when the
board starts is not shown again. The server, the access token and the
attribute name can be changed under **Anything to Braille** >
**ThingsBoard**; an empty token turns this feature off.

## Firmware updates (OTA)
The firmware version is `PROJECT_VER` in `a2b/CMakeLists.txt` and is
printed at boot. To publish a new version:
1. Increase `PROJECT_VER` (for example `1.1`) and run `idf.py build`.
2. Upload `build/anything_to_braille.bin` to an HTTPS address. We keep
   them in `ota_bins/` on `main`; use the raw address of the file, e.g.
   `https://raw.githubusercontent.com/AndreaEstepa/anything-to-braille-translator/main/ota_bins/v1.1/anything_to_braille_v1_1.bin`.
   The `github.com/.../tree/...` and `.../blob/...` pages do not work: they
   are web pages, not the file.
3. In ThingsBoard, set the shared attribute `fw_url` of the device to that
   address.

The board checks `fw_url` at boot and every time it changes. If the version
of that file is different from the running one, the board downloads it,
installs it in the other OTA partition and restarts. If it is the same
version, nothing is downloaded.

## Power saving
After 30 seconds without input, the board turns off the OLED, the LEDs and
the servos and goes into light sleep. Wi-Fi stays connected, so it wakes up
by itself when:
- A text arrives from the phone or the PC server.
- A line arrives from the serial monitor over Wi-Fi.
- The `frase` attribute changes in ThingsBoard.
- A key is pressed in the serial monitor. The keys typed while it wakes
  up may be lost, so check the line before pressing Enter.

The time can be changed under **Anything to Braille** >
**Segundos sin actividad antes del light sleep**.

## Run on the board
1. From `a2b/`, run `idf.py -p /dev/ttyUSB0 build flash monitor`.
2. Configure the Wi-Fi network from the access point's portal.
3. Once connected, enter a line such as `hola` at the `a2b>` prompt, or
   start the PC server and send a photo or text from `http://<PC IP>:8000/`.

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
