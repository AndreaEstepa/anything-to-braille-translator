#include "PcLink.hpp"

#include <atomic>
#include <cstdio>
#include <cstring>
#include "esp_log.h"
#include "esp_websocket_client.h"
#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "ServerDiscovery.hpp"

namespace {
constexpr char kLogTag[] = "ws";

PcLink::TextHandler s_onText = nullptr;
std::size_t s_maxTextBytes = 0;
const char* s_fallbackUri = nullptr;

// The client is created and destroyed by supervisorTask (it is recreated
// whenever the server has to be looked up again); the mutex protects it from
// sendStatus(), which runs in another task.
esp_websocket_client_handle_t s_client = nullptr;
SemaphoreHandle_t s_clientMutex = nullptr;
EventGroupHandle_t s_events = nullptr;
constexpr EventBits_t kConnected = BIT0;
constexpr EventBits_t kDisconnected = BIT1;
// The server closed the connection cleanly (e.g. it was restarted): the
// client stops and does not reconnect by itself.
constexpr EventBits_t kClosed = BIT2;
// Time the client may spend (re)connecting before the server is looked up
// again by mDNS (its IP may have changed).
constexpr TickType_t kReconnectWindow = pdMS_TO_TICKS(20000);
// Shorter when trying the fallback URI because mDNS found nothing: the server
// is probably starting, so it is better to look it up again soon.
constexpr TickType_t kFallbackWindow = pdMS_TO_TICKS(8000);

SemaphoreHandle_t s_addressMutex = nullptr;
char s_address[32] = "";
std::atomic<unsigned> s_addressVersion{0};

// Reassembly buffer: a text may arrive split in several events (frames
// bigger than the client buffer, or fragmented messages).
char* s_message = nullptr;
std::size_t s_messageLength = 0;
bool s_receiving = false;
bool s_overflow = false;

void handleData(const esp_websocket_event_data_t* data) {
    const bool firstFrame = data->op_code == 0x01;   // text
    const bool continuation = data->op_code == 0x00; // continuation frame
    if (!firstFrame && !(continuation && s_receiving))
        return; // binary, ping, pong, close...

    if (firstFrame && data->payload_offset == 0) {
        s_receiving = true;
        s_overflow = false;
        s_messageLength = 0;
    }
    if (data->data_len > 0) {
        std::size_t chunk = static_cast<std::size_t>(data->data_len);
        if (chunk > s_maxTextBytes - s_messageLength) {
            chunk = s_maxTextBytes - s_messageLength;
            s_overflow = true;
        }
        std::memcpy(s_message + s_messageLength, data->data_ptr, chunk);
        s_messageLength += chunk;
    }

    const bool frameComplete = data->payload_offset + data->data_len >= data->payload_len;
    if (!frameComplete || !data->fin)
        return;
    s_receiving = false;

    if (s_overflow) {
        ESP_LOGE(kLogTag, "Mensaje de mas de %u bytes descartado", static_cast<unsigned>(s_maxTextBytes));
        return;
    }
    if (s_messageLength == 0)
        return;
    ESP_LOGI(kLogTag, "Texto recibido (%u bytes): %.*s", static_cast<unsigned>(s_messageLength),
             static_cast<int>(s_messageLength), s_message);
    s_onText(s_message, s_messageLength);
}

void eventHandler(void*, esp_event_base_t, int32_t eventId, void* eventData) {
    switch (eventId) {
    case WEBSOCKET_EVENT_CONNECTED:
        xEventGroupClearBits(s_events, kDisconnected);
        xEventGroupSetBits(s_events, kConnected);
        break;
    case WEBSOCKET_EVENT_DISCONNECTED:
        ESP_LOGW(kLogTag, "Desconectado del servidor WebSocket; reintentando...");
        xEventGroupClearBits(s_events, kConnected);
        xEventGroupSetBits(s_events, kDisconnected);
        break;
    case WEBSOCKET_EVENT_CLOSED:
        ESP_LOGW(kLogTag, "El servidor ha cerrado la conexion");
        xEventGroupClearBits(s_events, kConnected);
        xEventGroupSetBits(s_events, kClosed);
        break;
    case WEBSOCKET_EVENT_DATA:
        handleData(static_cast<esp_websocket_event_data_t*>(eventData));
        break;
    case WEBSOCKET_EVENT_ERROR:
        ESP_LOGE(kLogTag, "Error en la conexion WebSocket");
        break;
    default:
        break;
    }
}

void publishAddress(const char* address) {
    xSemaphoreTake(s_addressMutex, portMAX_DELAY);
    std::snprintf(s_address, sizeof(s_address), "%s", address);
    xSemaphoreGive(s_addressMutex);
    ++s_addressVersion;
}

// "ws://192.168.1.37:8000/ws" -> "192.168.1.37:8000"
void addressFromUri(const char* uri, char* address, std::size_t size) {
    const char* start = std::strstr(uri, "://");
    start = start != nullptr ? start + 3 : uri;
    std::size_t length = std::strcspn(start, "/");
    if (length >= size)
        length = size - 1;
    std::memcpy(address, start, length);
    address[length] = '\0';
}

esp_websocket_client_handle_t createClient(const char* uri) {
    esp_websocket_client_config_t config = {};
    config.uri = uri;
    config.reconnect_timeout_ms = 5000;
    config.network_timeout_ms = 5000;
    // Detect a dead server quickly (by default it takes 120 s): a ping every
    // 5 s and the connection is dropped if no pong arrives within 12 s.
    config.ping_interval_sec = 5;
    config.pingpong_timeout_sec = 12;
    config.keep_alive_enable = true;
    config.keep_alive_idle = 5;
    config.keep_alive_interval = 3;
    config.keep_alive_count = 3;
    esp_websocket_client_handle_t client = esp_websocket_client_init(&config);
    if (client == nullptr)
        return nullptr;
    esp_websocket_register_events(client, WEBSOCKET_EVENT_ANY, eventHandler, nullptr);
    if (esp_websocket_client_start(client) != ESP_OK) {
        esp_websocket_client_destroy(client);
        return nullptr;
    }
    return client;
}

void supervisorTask(void*) {
    static char uri[96];
    static char address[32];
    while (true) {
        publishAddress("");
        const bool found = ServerDiscovery::find(uri, sizeof(uri), address, sizeof(address));
        if (!found) {
            std::snprintf(uri, sizeof(uri), "%s", s_fallbackUri);
            addressFromUri(uri, address, sizeof(address));
            ESP_LOGW(kLogTag, "Probando la URI de menuconfig: %s", uri);
        }

        xEventGroupClearBits(s_events, kConnected | kDisconnected | kClosed);
        xSemaphoreTake(s_clientMutex, portMAX_DELAY);
        s_client = createClient(uri);
        xSemaphoreGive(s_clientMutex);
        if (s_client == nullptr) {
            ESP_LOGE(kLogTag, "No se pudo crear el cliente WebSocket");
            vTaskDelay(pdMS_TO_TICKS(5000));
            continue;
        }

        // While the client manages to (re)connect within the window, keep it.
        // If the server closed the connection, look it up again right away.
        TickType_t window = found ? kReconnectWindow : kFallbackWindow;
        while (xEventGroupWaitBits(s_events, kConnected | kClosed, pdFALSE, pdFALSE, window) & kConnected) {
            window = kReconnectWindow;
            xEventGroupClearBits(s_events, kConnected);
            ESP_LOGI(kLogTag, "Conectado al PC. Abre en el movil: http://%s/", address);
            publishAddress(address);
            const EventBits_t bits = xEventGroupWaitBits(s_events, kDisconnected | kClosed, pdFALSE, pdFALSE, portMAX_DELAY);
            xEventGroupClearBits(s_events, kDisconnected);
            publishAddress("");
            if (bits & kClosed)
                break;
        }

        ESP_LOGW(kLogTag, "Sin conexion con %s; buscando el servidor otra vez", uri);
        xSemaphoreTake(s_clientMutex, portMAX_DELAY);
        esp_websocket_client_destroy(s_client);
        s_client = nullptr;
        xSemaphoreGive(s_clientMutex);
    }
}
}

namespace PcLink {

bool start(TextHandler onText, std::size_t maxTextBytes, const char* fallbackUri) {
    if (onText == nullptr || maxTextBytes == 0 || fallbackUri == nullptr || s_events != nullptr)
        return false;
    s_onText = onText;
    s_maxTextBytes = maxTextBytes;
    s_fallbackUri = fallbackUri;
    s_message = new char[maxTextBytes];
    s_clientMutex = xSemaphoreCreateMutex();
    s_addressMutex = xSemaphoreCreateMutex();
    s_events = xEventGroupCreate();
    if (s_clientMutex == nullptr || s_addressMutex == nullptr || s_events == nullptr)
        return false;
    return xTaskCreate(supervisorTask, "a2b_ws", 4096, nullptr, 5, nullptr) == pdPASS;
}

void sendStatus(const char* status) {
    if (s_clientMutex == nullptr)
        return;
    xSemaphoreTake(s_clientMutex, portMAX_DELAY);
    if (s_client != nullptr && esp_websocket_client_is_connected(s_client))
        esp_websocket_client_send_text(s_client, status, static_cast<int>(std::strlen(status)), pdMS_TO_TICKS(1000));
    xSemaphoreGive(s_clientMutex);
}

unsigned serverAddress(char* address, std::size_t size) {
    if (s_addressMutex == nullptr) {
        if (size > 0)
            address[0] = '\0';
        return 0;
    }
    xSemaphoreTake(s_addressMutex, portMAX_DELAY);
    std::snprintf(address, size, "%s", s_address);
    const unsigned version = s_addressVersion.load();
    xSemaphoreGive(s_addressMutex);
    return version;
}

}
