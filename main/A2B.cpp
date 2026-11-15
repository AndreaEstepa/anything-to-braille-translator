#include "nvs_flash.h"
#include "esp_log.h"
#include "storage.hpp"
#include "wifi_sta.hpp"
#include "access_point.hpp"
#include "ota_handler.hpp"

#include "sdkconfig.h"

static const char *TAG = "MAIN";

static const char *FIRMWARE_URL =
    "https://github.com/USUARIO/REPOSITORIO/"
    "releases/download/v1.0.0/firmware.bin";

extern "C" void app_main(void) {
    // 1. Inicializar NVS
    esp_err_t ret = nvs_flash_init();

    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);

    // 2. Inicializar subsistema WiFi
    WifiSta wifiSta(3); // 3 reintentos antes de fallar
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
        ESP_LOGW(TAG, "Iniciando Access Point para configuracion...");
        AccessPoint::start();
    } else {
        ESP_LOGI(TAG, "Modo STA activo y conectado a la red.");
    }

    OtaHandler::update(FIRMWARE_URL);
}
