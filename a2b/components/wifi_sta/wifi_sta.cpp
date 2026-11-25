#include "wifi_sta.hpp"
#include "esp_log.h"
#include "esp_netif.h"
#include <string.h>

static const char *TAG = "WIFI_STA";

WifiSta::WifiSta(int maxRetries) : maxRetries(maxRetries) {}

WifiSta::~WifiSta() {
    if (wifiEventGroup) {
        vEventGroupDelete(wifiEventGroup);
    }
}

void WifiSta::init() {
    wifiEventGroup = xEventGroupCreate();

    // The network stack and esp_wifi_init() are set up by the caller; the
    // station only adds its own interface and event handlers.
    esp_netif_create_default_wifi_sta();

    ESP_ERROR_CHECK(esp_event_handler_instance_register(
        WIFI_EVENT, ESP_EVENT_ANY_ID, &WifiSta::eventHandlerTrampoline, this, &wifiEventInstance));
    ESP_ERROR_CHECK(esp_event_handler_instance_register(
        IP_EVENT, IP_EVENT_STA_GOT_IP, &WifiSta::eventHandlerTrampoline, this, &ipEventInstance));
}

void WifiSta::eventHandlerTrampoline(void *arg, esp_event_base_t eventBase, int32_t eventId, void *eventData) {
    auto *self = static_cast<WifiSta *>(arg);
    if (self) {
        self->handleEvent(eventBase, eventId, eventData);
    }
}

void WifiSta::handleEvent(esp_event_base_t eventBase, int32_t eventId, void *eventData) {
    if (eventBase == WIFI_EVENT && eventId == WIFI_EVENT_STA_START) {
        if (isConnecting) {
            esp_wifi_connect();
        }
    } 
    else if (eventBase == WIFI_EVENT && eventId == WIFI_EVENT_STA_DISCONNECTED) {
        if (stayConnected) {
            // Connected before: the network dropped (router restart, out of
            // range...). Keep trying for as long as it takes.
            ESP_LOGW(TAG, "WiFi perdido; reconectando...");
            esp_wifi_connect();
            return;
        }
        if (!isConnecting) return;

        if (retryCount < maxRetries) {
            retryCount++;
            ESP_LOGW(TAG, "Reintentando conexion (%d/%d)...", retryCount, maxRetries);
            esp_wifi_connect();
        } else {
            ESP_LOGE(TAG, "No se pudo conectar a la red WiFi");
            xEventGroupSetBits(wifiEventGroup, WIFI_FAIL_BIT);
        }
    } 
    else if (eventBase == IP_EVENT && eventId == IP_EVENT_STA_GOT_IP) {
        auto *event = static_cast<ip_event_got_ip_t *>(eventData);
        ESP_LOGI(TAG, "IP obtenida: " IPSTR, IP2STR(&event->ip_info.ip));
        retryCount = 0;
        xEventGroupSetBits(wifiEventGroup, WIFI_CONNECTED_BIT);
    }
}

bool WifiSta::connect(const char *ssid, const char *password) {
    if (!ssid || strlen(ssid) == 0) return false;

    ESP_LOGI(TAG, "Conectando a SSID: %s", ssid);
    retryCount = 0;
    isConnecting = true;
    xEventGroupClearBits(wifiEventGroup, WIFI_CONNECTED_BIT | WIFI_FAIL_BIT);

    wifi_config_t wifiConfig = {};
    strlcpy(reinterpret_cast<char *>(wifiConfig.sta.ssid), ssid, sizeof(wifiConfig.sta.ssid));
    strlcpy(reinterpret_cast<char *>(wifiConfig.sta.password), password, sizeof(wifiConfig.sta.password));
    wifiConfig.sta.threshold.authmode = WIFI_AUTH_OPEN;

    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &wifiConfig));
    ESP_ERROR_CHECK(esp_wifi_start());

    EventBits_t bits = xEventGroupWaitBits(
        wifiEventGroup, WIFI_CONNECTED_BIT | WIFI_FAIL_BIT, pdFALSE, pdFALSE, portMAX_DELAY);

    isConnecting = false;

    if (bits & WIFI_CONNECTED_BIT) {
        ESP_LOGI(TAG, "Conexion STA exitosa");
        stayConnected = true;
        return true;
    }

    return false;
}