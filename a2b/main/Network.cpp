#include "Network.hpp"

#include "esp_err.h"
#include "esp_event.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_wifi.h"
#include "nvs_flash.h"
#include "sdkconfig.h"
#include "access_point.hpp"
#include "storage.hpp"
#include "wifi_sta.hpp"

namespace {
constexpr char kLogTag[] = "network";

void initNvs() {
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);
}

// Shared by the station and the access point, so it is done here, once,
// before either of them starts.
void initNetworkStack() {
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    const wifi_init_config_t config = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&config));
}
}

namespace Network {

bool connectOrConfigure() {
    initNvs();
    initNetworkStack();

    // Static: its event handlers keep a pointer to it for the whole runtime.
    static WifiSta wifiSta(CONFIG_ESP_MAXIMUM_RETRY);
    wifiSta.init();

    char ssid[Storage::SSID_BUFFER_SIZE] = {0};
    char password[Storage::PASSWORD_BUFFER_SIZE] = {0};
    const bool hasCredentials = Storage::readWifiCredentials(ssid, sizeof(ssid), password, sizeof(password));

    if (hasCredentials && wifiSta.connect(ssid, password)) {
        ESP_LOGI(kLogTag, "Modo STA activo y conectado a la red.");
        return true;
    }
    ESP_LOGW(kLogTag, "Iniciando Access Point para configuracion...");
    AccessPoint::start();
    return false;
}

}
