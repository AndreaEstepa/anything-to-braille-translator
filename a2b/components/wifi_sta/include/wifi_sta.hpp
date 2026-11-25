#ifndef WIFI_STA_HPP
#define WIFI_STA_HPP

#include <atomic>
#include "esp_wifi.h"
#include "esp_event.h"
#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"

class WifiSta {
public:
    explicit WifiSta(int maxRetries = 3);
    ~WifiSta();

    // Requires esp_netif_init(), the default event loop and esp_wifi_init().
    void init();
    // Blocks until connected (true) or maxRetries attempts failed (false).
    // Once connected, it reconnects by itself whenever the network drops.
    bool connect(const char *ssid, const char *password);

private:
    static constexpr EventBits_t WIFI_CONNECTED_BIT = BIT0;
    static constexpr EventBits_t WIFI_FAIL_BIT = BIT1;

    EventGroupHandle_t wifiEventGroup{nullptr};
    esp_event_handler_instance_t wifiEventInstance{nullptr};
    esp_event_handler_instance_t ipEventInstance{nullptr};

    int maxRetries;
    int retryCount{0};
    // Written by connect() and read by the event loop task.
    std::atomic<bool> isConnecting{false};
    std::atomic<bool> stayConnected{false};

    static void eventHandlerTrampoline(void *arg, esp_event_base_t eventBase, int32_t eventId, void *eventData);
    void handleEvent(esp_event_base_t eventBase, int32_t eventId, void *eventData);
};

#endif // WIFI_STA_HPP