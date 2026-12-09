#include "ota_handler.hpp"

#include "esp_crt_bundle.h"
#include "esp_err.h"
#include "esp_http_client.h"
#include "esp_https_ota.h"
#include "esp_log.h"
#include "esp_system.h"

static const char *TAG = "OTA_HANDLER";

bool OtaHandler::update(const char *firmwareUrl)
{
    if (firmwareUrl == nullptr) {
        ESP_LOGE(TAG, "URL de firmware no valida");
        return false;
    }
    ESP_LOGI(TAG, "Iniciando OTA desde %s", firmwareUrl);

    esp_http_client_config_t httpConfig = {};
    httpConfig.url = firmwareUrl;
    // Bundle de certificados de ESP-IDF: no hace falta guardar el
    // certificado de GitHub en el proyecto. El nombre del certificado se
    // sigue comprobando.
    httpConfig.crt_bundle_attach = esp_crt_bundle_attach;
    httpConfig.timeout_ms = 30000;
    httpConfig.keep_alive_enable = true;
    // Las redirecciones de GitHub (releases) tienen URLs y cabeceras muy
    // largas: con el buffer por defecto (512) fallan.
    httpConfig.buffer_size = 2048;
    httpConfig.buffer_size_tx = 2048;

    esp_https_ota_config_t otaConfig = {};
    otaConfig.http_config = &httpConfig;

    // esp_https_ota descarga el .bin, lo escribe en la otra particion OTA,
    // valida la imagen y la marca para el siguiente arranque.
    const esp_err_t result = esp_https_ota(&otaConfig);
    if (result != ESP_OK) {
        ESP_LOGE(TAG, "OTA fallida: %s", esp_err_to_name(result));
        return false;
    }
    ESP_LOGI(TAG, "OTA completada correctamente; reiniciando");
    esp_restart(); // no vuelve
}
