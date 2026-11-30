// Composition root: creates the modules and wires them together.
//
//   serial console  -.
//   Wi-Fi monitor   -+-> TextInbox -> main loop -> BrailleOutput -> views
//   PC server (WS)  -'                                (console, OLED, LEDs)
#include <cstddef>
#include <cstdio>
#include <cstring>
#include <iterator>
#include "esp_log.h"
#include "sdkconfig.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "encoding/UTF8.hpp"
#include "GpioLedDisplay.hpp"
#include "OledDisplay.hpp"
#include "pipeline/TextToBraillePipeline.hpp"
#include "serialization/JSONSerializer.hpp"
#include "translation/BasicBrailleTranslator.hpp"
#include "BrailleOutput.hpp"
#include "BraillePresenter.hpp"
#include "ConsoleLineReader.hpp"
#include "ConsoleOutput.hpp"
#include "ConsoleView.hpp"
#include "LedView.hpp"
#include "Network.hpp"
#include "PcLink.hpp"
#include "RemoteConsole.hpp"
#include "ServerDiscovery.hpp"
#include "TextInbox.hpp"
#include <algorithm>
#include <cstring>
#include <string>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include "esp_websocket_client.h"

struct WsMensaje {
    char texto[256];
};
static QueueHandle_t s_cola_rx = nullptr;
constexpr const char *WS_URI    = "ws://192.168.1.176:8765";
static const char *TAG = "WS_RX";

namespace {
constexpr char kLogTag[] = "a2b";
static_assert(BrailleOutput::kMaxTextBytes >= TextInbox::kMaxMessageBytes, "BrailleOutput must fit any queued text");

// Each display is optional: if one fails to start, the others keep working.
a2b::GpioLedDisplay& initLeds() {
    static a2b::GpioLedDisplay leds({
        static_cast<gpio_num_t>(CONFIG_A2B_LED_DOT1_GPIO),
        static_cast<gpio_num_t>(CONFIG_A2B_LED_DOT2_GPIO),
        static_cast<gpio_num_t>(CONFIG_A2B_LED_DOT3_GPIO),
        static_cast<gpio_num_t>(CONFIG_A2B_LED_DOT4_GPIO),
        static_cast<gpio_num_t>(CONFIG_A2B_LED_DOT5_GPIO),
        static_cast<gpio_num_t>(CONFIG_A2B_LED_DOT6_GPIO),
    });
    if (leds.init() != a2b::DisplayStatus::Success)
        ESP_LOGE(kLogTag, "LED display initialization failed; continuing without the LEDs");
    return leds;
}

// Pins and panel size come from menuconfig: SSD1306 Configuration.
a2b::OledDisplay& initOled() {
    static a2b::OledDisplay oled({
        .sdaGpio = CONFIG_SDA_GPIO,
        .sclGpio = CONFIG_SCL_GPIO,
        .resetGpio = CONFIG_RESET_GPIO,
        .width = 128,
#if CONFIG_SSD1306_128x32
        .height = 32,
#else
        .height = 64,
#endif
#if CONFIG_FLIP
        .flip = true,
#else
        .flip = false,
#endif
    });
    if (!oled.init())
        ESP_LOGE(kLogTag, "OLED initialization failed; continuing without the screen");
    return oled;
}

// Serial console input: runs in its own task because readLine() blocks.
void consoleTask(void* arg) {
    auto* console = static_cast<ConsoleLineReader*>(arg);
    static char line[TextInbox::kMaxLineBytes + 1];
    while (true) {
        consolePrintf("\na2b> ");
        std::size_t length = 0;
        if (!console->readLine(line, sizeof(line), length)) {
            ESP_LOGE(kLogTag, "Input line exceeds %u UTF-8 bytes", static_cast<unsigned>(TextInbox::kMaxLineBytes));
            continue;
        }
        TextInbox::submit(TextInbox::Source::Console, line, length, pdMS_TO_TICKS(100));
    }
}

void onRemoteLine(const char* line, std::size_t length) {
    TextInbox::submit(TextInbox::Source::RemoteConsole, line, length, pdMS_TO_TICKS(100));
}

// Called from the WebSocket task: never block it.
void onPcText(const char* text, std::size_t length) {
    TextInbox::submit(TextInbox::Source::PcServer, text, length, 0);
}

// OLED idle screen: where to open the web page from the phone.
void showServerOnOled(a2b::OledDisplay& oled, const char* serverAddress) {
    if (serverAddress[0] == '\0') {
        oled.setIdleLines("Buscando PC...", "Escribe texto", "por consola");
    } else {
        // "192.168.1.37:8000" does not fit in 16 characters: IP and port apart.
        char ip[32];
        std::snprintf(ip, sizeof(ip), "%s", serverAddress);
        char* colon = std::strrchr(ip, ':');
        char portLine[17] = "";
        if (colon != nullptr) {
            *colon = '\0';
            std::snprintf(portLine, sizeof(portLine), "puerto %s", colon + 1);
        }
        oled.setIdleLines("Movil: http://", ip, portLine);
    }
    oled.clear();
static void websocket_event_handler(void *handler_args, esp_event_base_t base,
                                    int32_t event_id, void *event_data) {
    auto *data = static_cast<esp_websocket_event_data_t *>(event_data);

    switch (event_id) {
        case WEBSOCKET_EVENT_CONNECTED:
            ESP_LOGI(TAG, "Conectado al servidor Python");
            break;

        case WEBSOCKET_EVENT_DISCONNECTED:
            ESP_LOGW(TAG, "Desconectado del servidor WebSocket");
            break;

        case WEBSOCKET_EVENT_DATA:
            // op_code 0x01 indica frame de texto UTF-8
            if (data->op_code == 0x01 && data->data_len > 0) {
                ESP_LOGI(TAG, "Recibido: %.*s", data->data_len, data->data_ptr);
            }
            break;

        case WEBSOCKET_EVENT_ERROR:
            ESP_LOGE(TAG, "Error en la conexión WebSocket");
            break;

        default:
            break;
    }
}
} // namespace

extern "C" void app_main(void) {
    // First of all, so the Wi-Fi monitor can replay the boot logs.
    RemoteConsole::init();
    if (!Network::connectOrConfigure()) {
        ESP_LOGW(kLogTag, "Sin WiFi: configura la red desde el portal del Access Point. "
                          "La consola a2b se activara cuando el ESP32 se conecte a una red.");
        return;
    }
    if (!TextInbox::init()) {
        ESP_LOGE(kLogTag, "No hay memoria para la cola de textos");
        return;
    }

    static ConsoleLineReader console;
    if (!console.init())
        return;

    static ConsoleView consoleView;
    static LedView ledView(initLeds());
    static a2b::OledDisplay& oled = initOled();
    static a2b::CharacterView* const views[] = {&consoleView, &oled, &ledView};

    static const a2b::UTF8 decoder{};
    // OCR text may contain symbols without a Braille pattern: skip them.
    static const a2b::BasicBrailleTranslator translator(true);
    static const a2b::JSONSerializer serializer{};
    static const a2b::TextToBraillePipeline pipeline(decoder, translator);
    static BraillePresenter presenter(views, std::size(views), CONFIG_A2B_CELL_INTERVAL_MS);
    static BrailleOutput output(pipeline, serializer, presenter);

    ServerDiscovery::init();
    RemoteConsole::start(CONFIG_A2B_REMOTE_CONSOLE_PORT, onRemoteLine);
    PcLink::start(onPcText, TextInbox::kMaxMessageBytes);
    xTaskCreate(consoleTask, "a2b_console", 4096, &console, 5, nullptr);

    static TextInbox::Message message;
    unsigned shownServerVersion = ~0u;
    while (true) {
        // Only this task uses the views, so the OLED idle screen is drawn here.
        char serverAddress[32];
        const unsigned serverVersion = PcLink::serverAddress(serverAddress, sizeof(serverAddress));
        if (serverVersion != shownServerVersion) {
            shownServerVersion = serverVersion;
            showServerOnOled(oled, serverAddress);
    esp_websocket_client_config_t ws_cfg = {};
    ws_cfg.uri = WS_URI;
    ws_cfg.reconnect_timeout_ms = 5000;

    esp_websocket_client_handle_t client = esp_websocket_client_init(&ws_cfg);
    esp_websocket_register_events(client, WEBSOCKET_EVENT_ANY, websocket_event_handler, client);
    ESP_ERROR_CHECK(esp_websocket_client_start(client));

    while (true) {
        std::fputs("\na2b> ", stdout);
        std::fflush(stdout);

        WsMensaje rx_msg;
        s_cola_rx = xQueueCreate(10, sizeof(WsMensaje));
        

        std::size_t inputLength = 0;
        if (!console.readLine(input, sizeof(input), inputLength)) {
            ESP_LOGE(kLogTag, "Input line exceeds %u UTF-8 bytes", static_cast<unsigned>(kMaxInputBytes));
            continue;
        }
        if (!TextInbox::receive(message, pdMS_TO_TICKS(500)))
            continue;

        // Typed input is ignored while the text is shown. (Not
        // console.discardPending(): it would block on the UART lock held by
        // the console task while it waits for input.)
        TextInbox::setBusy(true);
        console.setMuted(true);
        PcLink::sendStatus("BUSY");
        output.show(message.text, message.length);
        console.setMuted(false);
        TextInbox::setBusy(false);
        PcLink::sendStatus("READY");
        consolePrintf("\na2b> ");
        processLine(input, inputLength, pipeline, serializer, presenter);
        // Anything typed while the sentence was being shown is ignored.
        console.discardPending();

        if (xQueueReceive(s_cola_rx, &rx_msg, pdMS_TO_TICKS(100)) == pdTRUE) {
            std::string comando(rx_msg.texto);
            ESP_LOGI(TAG, "Mensaje procesado en app_main: %s", comando.c_str());

           /*
           ######################################################
            Control de motores con el comando "comando"
           ######################################################
           */
        }
    }
}
}
