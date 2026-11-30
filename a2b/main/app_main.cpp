#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <iterator>
#include "esp_err.h"
#include "esp_log.h"
#include "nvs_flash.h"
#include "sdkconfig.h"
#include "access_point.hpp"
#include "storage.hpp"
#include "wifi_sta.hpp"
#include "encoding/UTF8.hpp"
#include "GpioLedDisplay.hpp"
#include "OledDisplay.hpp"
#include "pipeline/TextToBraillePipeline.hpp"
#include "serialization/JSONSerializer.hpp"
#include "translation/BasicBrailleTranslator.hpp"
#include "BraillePresenter.hpp"
#include "ConsoleLineReader.hpp"
#include "ConsoleView.hpp"
#include "LedView.hpp"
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
constexpr std::size_t kMaxInputBytes = 128;
constexpr std::size_t kCodePointCapacity = kMaxInputBytes;
constexpr std::size_t kCellCapacity = kCodePointCapacity * 2;
constexpr std::size_t kJsonCapacity = kCellCapacity * 4 + 2;

void initNvs() {
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);
}

// Connects as station with the stored credentials, or starts the access point
// and configuration portal when there are none or the connection fails.
// Returns true when connected as station.
bool startNetwork() {
    // Static: its event handlers keep a pointer to it for the whole runtime.
    static WifiSta wifiSta(CONFIG_ESP_MAXIMUM_RETRY);
    wifiSta.init();

    Storage::init();

    char ssid[Storage::SSID_BUFFER_SIZE] = {0};
    char password[Storage::PASSWORD_BUFFER_SIZE] = {0};
    const bool hasCredentials = Storage::readWifiCredentials(ssid, sizeof(ssid), password, sizeof(password));

    const bool isConnected = hasCredentials && wifiSta.connect(ssid, password);
    if (!isConnected) {
        ESP_LOGW(kLogTag, "Iniciando Access Point para configuracion...");
        AccessPoint::start();
    } else {
        ESP_LOGI(kLogTag, "Modo STA activo y conectado a la red.");
    }
    return isConnected;
}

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

void logPipelineError(const a2b::PipelineResult& result) {
    switch (result.stage) {
    case a2b::PipelineStage::Decode:
        ESP_LOGE(kLogTag, "UTF-8 decoding failed (status=%u, offset=%u)", static_cast<unsigned>(result.decodeResult->status), static_cast<unsigned>(result.decodeResult->errorOffset));
        break;
    case a2b::PipelineStage::Translate:
        ESP_LOGE(kLogTag, "Braille translation failed (status=%u, offset=%u)", static_cast<unsigned>(result.translationResult->status), static_cast<unsigned>(result.translationResult->errorOffset));
        break;
    case a2b::PipelineStage::Complete:
        break;
    }
}

void processLine(
    const char* input,
    std::size_t inputLength,
    const a2b::TextToBraillePipeline& pipeline,
    const a2b::Serializer& serializer,
    BraillePresenter& presenter) {
    static char32_t codePoints[kCodePointCapacity];
    static a2b::BrailleCell cells[kCellCapacity];
    static std::size_t cellSources[kCellCapacity];
    static char jsonOutput[kJsonCapacity];

    const a2b::PipelineResult result = pipeline.convert(reinterpret_cast<const std::uint8_t*>(input), inputLength, codePoints, kCodePointCapacity, cells, kCellCapacity, cellSources);
    if (!result.succeeded()) {
        logPipelineError(result);
        return;
    }
    const std::size_t cellCount = result.translationResult->cellsWritten;

    const a2b::SerializeResult serializeResult = serializer.serialize(cells, cellCount, jsonOutput, sizeof(jsonOutput));
    if (serializeResult.status == a2b::SerializeStatus::Success)
        ESP_LOGI(kLogTag, "Braille JSON: %s", jsonOutput);
    else
        ESP_LOGE(kLogTag, "JSON serialization failed (status=%u, required=%u)", static_cast<unsigned>(serializeResult.status), static_cast<unsigned>(serializeResult.requiredCapacity));

    presenter.present(codePoints, cells, cellSources, cellCount);
}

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

extern "C" void app_main(void) {
    initNvs();
    if (!startNetwork()) {
        // Configuration mode: the web portal keeps running in its own task and
        // restarts the board once credentials are saved.
        ESP_LOGW(kLogTag, "Sin WiFi: configura la red desde el portal del Access Point. "
                          "La consola a2b se activara cuando el ESP32 se conecte a una red.");
        return;
    }

    static ConsoleLineReader console;
    if (!console.init())
        return;

    static ConsoleView consoleView;
    static LedView ledView(initLeds());
    static a2b::CharacterView* const views[] = {&consoleView, &initOled(), &ledView};

    static const a2b::UTF8 decoder{};
    static const a2b::BasicBrailleTranslator translator{};
    static const a2b::JSONSerializer serializer{};
    static const a2b::TextToBraillePipeline pipeline(decoder, translator);
    static BraillePresenter presenter(views, std::size(views), CONFIG_A2B_CELL_INTERVAL_MS);
    static char input[kMaxInputBytes + 1];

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
        if (inputLength == 0)
            continue;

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
