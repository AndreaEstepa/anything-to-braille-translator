#include "ThingsBoardLink.hpp"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include "cJSON.h"
#include "esp_crt_bundle.h"
#include "esp_http_client.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

namespace {
constexpr char kLogTag[] = "thingsboard";
constexpr int kPollTimeoutMs = 30000;
constexpr int kHttpMarginMs = 10000;
constexpr TickType_t kRetryDelay = pdMS_TO_TICKS(5000);
constexpr std::size_t kBodyFactor = 6;
constexpr std::size_t kBodyExtra = 64;

constexpr std::size_t kMaxUrlBytes = 511;

ThingsBoardLink::Config s_config = {};
ThingsBoardLink::TextHandler s_onText = nullptr;
ThingsBoardLink::FirmwareUrlHandler s_onFirmwareUrl = nullptr;

char* s_body = nullptr;
std::size_t s_bodyCapacity = 0;
std::size_t s_bodyLength = 0;
bool s_bodyOverflow = false;
char* s_lastText = nullptr;
bool s_haveLastText = false;
char s_lastUrl[kMaxUrlBytes + 1] = "";
bool s_haveLastUrl = false;

esp_err_t onHttpEvent(esp_http_client_event_t* event) {
    if (event->event_id == HTTP_EVENT_ON_DATA && event->data_len > 0) {
        const auto length = static_cast<std::size_t>(event->data_len);
        if (s_bodyLength + length >= s_bodyCapacity) {
            s_bodyOverflow = true;
            return ESP_OK;
        }
        std::memcpy(s_body + s_bodyLength, event->data, length);
        s_bodyLength += length;
        s_body[s_bodyLength] = '\0';
    }
    return ESP_OK;
}

int httpGet(const char* url, int timeoutMs) {
    s_bodyLength = 0;
    s_bodyOverflow = false;
    s_body[0] = '\0';

    esp_http_client_config_t config = {};
    config.url = url;
    config.method = HTTP_METHOD_GET;
    config.timeout_ms = timeoutMs;
    config.crt_bundle_attach = esp_crt_bundle_attach;
    config.event_handler = onHttpEvent;
    esp_http_client_handle_t client = esp_http_client_init(&config);
    if (client == nullptr) {
        ESP_LOGE(kLogTag, "No se pudo crear el cliente HTTPS");
        return -1;
    }
    const esp_err_t result = esp_http_client_perform(client);
    const int status = esp_http_client_get_status_code(client);
    esp_http_client_cleanup(client);
    if (result != ESP_OK) {
        ESP_LOGW(kLogTag, "Peticion fallida (%s)", esp_err_to_name(result));
        return -1;
    }
    if (s_bodyOverflow) {
        ESP_LOGE(kLogTag, "Respuesta demasiado larga: frase de mas de %u bytes descartada",
                 static_cast<unsigned>(s_config.maxTextBytes));
        return -1;
    }
    return status;
}

const char* findAttribute(const cJSON* root, const char* name) {
    const cJSON* parent = cJSON_GetObjectItemCaseSensitive(root, "shared");
    if (parent == nullptr)
        parent = root;
    const cJSON* value = cJSON_GetObjectItemCaseSensitive(parent, name);
    return cJSON_IsString(value) ? value->valuestring : nullptr;
}

bool remember(const char* value, char* last, std::size_t capacity, bool& haveLast, const char* what) {
    const std::size_t length = std::strlen(value);
    if (length >= capacity) {
        ESP_LOGE(kLogTag, "%s de %u bytes descartada (maximo %u)", what, static_cast<unsigned>(length),
                 static_cast<unsigned>(capacity - 1));
        return false;
    }
    const bool changed = !haveLast || std::strcmp(value, last) != 0;
    std::memcpy(last, value, length + 1);
    haveLast = true;
    return changed && length > 0;
}

void handleBody(bool showText) {
    cJSON* root = cJSON_Parse(s_body);
    if (root == nullptr) {
        if (s_bodyLength > 0)
            ESP_LOGW(kLogTag, "Respuesta no valida: %s", s_body);
        return;
    }
    const char* text = findAttribute(root, s_config.textAttribute);
    if (text != nullptr && remember(text, s_lastText, s_config.maxTextBytes + 1, s_haveLastText, "Frase") && showText) {
        ESP_LOGI(kLogTag, "Frase recibida: %s", text);
        s_onText(text, std::strlen(text));
    }
    const char* url = findAttribute(root, s_config.firmwareAttribute);
    const bool newUrl = url != nullptr && remember(url, s_lastUrl, sizeof(s_lastUrl), s_haveLastUrl, "URL");
    cJSON_Delete(root);
    if (newUrl) {
        ESP_LOGI(kLogTag, "Firmware en %s: %s", s_config.firmwareAttribute, s_lastUrl);
        s_onFirmwareUrl(s_lastUrl);
    }
}

bool readCurrentValues(bool showText) {
    static char url[256];
    std::snprintf(url, sizeof(url), "%s/api/v1/%s/attributes?sharedKeys=%s,%s", s_config.server, s_config.token,
                  s_config.textAttribute, s_config.firmwareAttribute);
    const int status = httpGet(url, kHttpMarginMs);
    if (status != 200) {
        if (status > 0)
            ESP_LOGW(kLogTag, "Lectura del atributo: HTTP %d", status);
        return false;
    }
    handleBody(showText);
    return true;
}

void linkTask(void*) {
    static char pollUrl[256];
    std::snprintf(pollUrl, sizeof(pollUrl), "%s/api/v1/%s/attributes/updates?timeout=%d", s_config.server,
                  s_config.token, kPollTimeoutMs);

    while (!readCurrentValues(false))
        vTaskDelay(kRetryDelay);
    ESP_LOGI(kLogTag, "Esperando cambios en los atributos compartidos '%s' y '%s'", s_config.textAttribute,
             s_config.firmwareAttribute);

    while (true) {
        const int status = httpGet(pollUrl, kPollTimeoutMs + kHttpMarginMs);
        if (status == 200) {
            handleBody(true);
            continue;
        }
        if (status == 408)
            continue;
        if (status > 0)
            ESP_LOGW(kLogTag, "Long polling: HTTP %d", status);
        vTaskDelay(kRetryDelay);
        readCurrentValues(true);
    }
}
}

namespace ThingsBoardLink {
bool start(const Config& config, TextHandler onText, FirmwareUrlHandler onFirmwareUrl) {
    if (onText == nullptr || onFirmwareUrl == nullptr || config.maxTextBytes == 0 || s_onText != nullptr ||
        config.server == nullptr || config.token == nullptr || config.textAttribute == nullptr ||
        config.firmwareAttribute == nullptr)
        return false;
    if (config.token[0] == '\0') {
        ESP_LOGI(kLogTag, "Sin token de ThingsBoard: desactivado");
        return false;
    }
    s_bodyCapacity = config.maxTextBytes * kBodyFactor + kBodyExtra;
    s_body = static_cast<char*>(std::malloc(s_bodyCapacity));
    s_lastText = static_cast<char*>(std::malloc(config.maxTextBytes + 1));
    if (s_body == nullptr || s_lastText == nullptr) {
        std::free(s_body);
        std::free(s_lastText);
        s_body = s_lastText = nullptr;
        ESP_LOGE(kLogTag, "Sin memoria para el enlace con ThingsBoard");
        return false;
    }
    s_config = config;
    s_onText = onText;
    s_onFirmwareUrl = onFirmwareUrl;
    if (xTaskCreate(linkTask, "a2b_tb", 10240, nullptr, 4, nullptr) != pdPASS) {
        ESP_LOGE(kLogTag, "No se pudo crear la tarea de ThingsBoard");
        s_onText = nullptr;
        return false;
    }
    return true;
}

}
