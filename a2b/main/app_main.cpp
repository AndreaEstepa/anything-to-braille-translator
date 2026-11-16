#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cerrno>
#include <fcntl.h>
#include <unistd.h>
#include "driver/uart.h"
#include "driver/uart_vfs.h"
#include "esp_err.h"
#include "esp_log.h"
#include "nvs_flash.h"
#include "sdkconfig.h"
#include "access_point.hpp"
#include "storage.hpp"
#include "wifi_sta.hpp"
#include "a2b/translation/BasicBrailleTranslator.hpp"
#include "a2b/serialization/JSONSerializer.hpp"
#include "a2b/encoding/UTF8.hpp"
#include "a2b/pipeline/TextToBraillePipeline.hpp"

namespace {
constexpr char kLogTag[] = "a2b";
constexpr std::size_t kMaxInputBytes = 128;
constexpr std::size_t kInputBufferCapacity = kMaxInputBytes + 2;
constexpr std::size_t kCodePointCapacity = kMaxInputBytes;
constexpr std::size_t kCellCapacity = kCodePointCapacity * 2;
constexpr std::size_t kJsonCapacity = kCellCapacity * 4 + 2;

bool initializeConsoleInput() {
    if (!uart_is_driver_installed(UART_NUM_0)) {
        const esp_err_t installResult = uart_driver_install(UART_NUM_0, 256, 0, 0, nullptr, 0);
        if (installResult != ESP_OK) {
            ESP_LOGE(kLogTag, "UART driver installation failed (error=%d)", static_cast<int>(installResult));
            return false;
        }
    }

    uart_vfs_dev_use_driver(UART_NUM_0);
    if (uart_vfs_dev_port_set_rx_line_endings(UART_NUM_0, ESP_LINE_ENDINGS_CR) != 0) {
        ESP_LOGE(kLogTag, "Failed to configure UART input line endings (errno=%d)", errno);
        return false;
    }
    if (fcntl(STDIN_FILENO, F_SETFL, 0) != 0) {
        ESP_LOGE(kLogTag, "Failed to enable blocking console input (errno=%d)", errno);
        return false;
    }
    return true;
}

void processInput(
    const char* input,
    std::size_t inputLength,
    const a2b::TextToBraillePipeline& pipeline,
    const a2b::Serializer& serializer) {
    static char32_t codePoints[kCodePointCapacity];
    static a2b::BrailleCell cells[kCellCapacity];
    static char jsonOutput[kJsonCapacity];

    const a2b::PipelineResult result = pipeline.convert(reinterpret_cast<const std::uint8_t*>(input), inputLength, codePoints, kCodePointCapacity, cells, kCellCapacity);
    if (!result.succeeded()) {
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
        return;
    }

    const a2b::SerializeResult serializeResult = serializer.serialize(cells, result.translationResult->cellsWritten, jsonOutput, sizeof(jsonOutput));
    if (serializeResult.status != a2b::SerializeStatus::Success) {
        ESP_LOGE(kLogTag, "JSON serialization failed (status=%u, required=%u)", static_cast<unsigned>(serializeResult.status), static_cast<unsigned>(serializeResult.requiredCapacity));
        return;
    }
    ESP_LOGI(kLogTag, "Braille JSON: %s", jsonOutput);
}

void discardRestOfLine() {
    int character;
    while ((character = std::fgetc(stdin)) != '\n' && character != EOF) {}
}
}

extern "C" void app_main(void) {
    // 1. Inicializar NVS
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);

    // 2. Inicializar subsistema WiFi
    WifiSta wifiSta(CONFIG_ESP_MAXIMUM_RETRY);
    wifiSta.init();

    // 3. Montar SPIFFS y leer credenciales
    Storage::init();

    char ssid[33] = {0};
    char password[64] = {0};
    bool hasCredentials = Storage::readWifiCredentials(ssid, sizeof(ssid), password, sizeof(password));

    bool isConnected = false;

    // 4. Intentar conectar a STA si hay credenciales
    if (hasCredentials) {
        isConnected = wifiSta.connect(ssid, password);
    }

    // 5. Lanzar AP si no hay credenciales o fallo la conexion
    if (!isConnected) {
        ESP_LOGW(kLogTag, "Iniciando Access Point para configuracion...");
        AccessPoint::start();
    } else {
        ESP_LOGI(kLogTag, "Modo STA activo y conectado a la red.");
    }

    a2b::UTF8 decoder;
    a2b::BasicBrailleTranslator translator;
    a2b::JSONSerializer serializer;
    const a2b::TextToBraillePipeline pipeline(decoder, translator);
    char input[kInputBufferCapacity];

    if (!initializeConsoleInput())
        return;

    while (true) {
        std::fputs("a2b> ", stdout);
        std::fflush(stdout);
        if (std::fgets(input, sizeof(input), stdin) == nullptr) {
            if (std::ferror(stdin))
                ESP_LOGE(kLogTag, "Failed to read from the serial console");
            break;
        }

        std::size_t inputLength = std::strlen(input);
        const bool hasNewline = inputLength > 0 && input[inputLength - 1] == '\n';
        if (!hasNewline && !std::feof(stdin)) {
            discardRestOfLine();
            ESP_LOGE(kLogTag, "Input line exceeds %u UTF-8 bytes", static_cast<unsigned>(kMaxInputBytes));
            continue;
        }
        if (hasNewline)
            input[--inputLength] = '\0';
        if (inputLength > 0 && input[inputLength - 1] == '\r')
            input[--inputLength] = '\0';
        processInput(input, inputLength, pipeline, serializer);
    }
}