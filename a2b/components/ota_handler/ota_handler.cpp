#include "ota_handler.hpp"

#include <cstring>

#include "esp_app_desc.h"
#include "esp_crt_bundle.h"
#include "esp_err.h"
#include "esp_http_client.h"
#include "esp_https_ota.h"
#include "esp_log.h"
#include "esp_system.h"

static const char *TAG = "OTA_HANDLER";

bool OtaHandler::update(const char *firmwareUrl)
{
    if (firmwareUrl == nullptr || firmwareUrl[0] == '\0') {
        ESP_LOGE(TAG, "URL de firmware no valida");
        return false;
    }
    ESP_LOGI(TAG, "Comprobando firmware en %s", firmwareUrl);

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

    esp_https_ota_handle_t handle = nullptr;
    esp_err_t result = esp_https_ota_begin(&otaConfig, &handle);
    if (result != ESP_OK) {
        ESP_LOGE(TAG, "OTA fallida: %s", esp_err_to_name(result));
        return false;
    }

    // Se lee solo la cabecera de la imagen para saber su version: si es la
    // misma que la instalada no se descarga (asi se puede comprobar la URL
    // en cada arranque sin reinstalar en bucle).
    esp_app_desc_t remote = {};
    result = esp_https_ota_get_img_desc(handle, &remote);
    if (result != ESP_OK) {
        ESP_LOGE(TAG, "Cabecera del firmware no valida: %s", esp_err_to_name(result));
        esp_https_ota_abort(handle);
        return false;
    }
    const char *current = esp_app_get_description()->version;
    if (std::strncmp(remote.version, current, sizeof(remote.version)) == 0) {
        ESP_LOGI(TAG, "La version %s ya esta instalada: no hay actualizacion", current);
        esp_https_ota_abort(handle);
        return false;
    }
    ESP_LOGI(TAG, "Actualizando de la version %s a la %s", current, remote.version);

    // Descarga el resto del .bin y lo escribe en la otra particion OTA.
    do {
        result = esp_https_ota_perform(handle);
    } while (result == ESP_ERR_HTTPS_OTA_IN_PROGRESS);

    if (result == ESP_OK && !esp_https_ota_is_complete_data_received(handle)) {
        ESP_LOGE(TAG, "Descarga incompleta");
        result = ESP_FAIL;
    }
    if (result != ESP_OK) {
        ESP_LOGE(TAG, "OTA fallida: %s", esp_err_to_name(result));
        esp_https_ota_abort(handle);
        return false;
    }
    // Valida la imagen y la marca para el siguiente arranque.
    result = esp_https_ota_finish(handle);
    if (result != ESP_OK) {
        ESP_LOGE(TAG, "OTA fallida: %s", esp_err_to_name(result));
        return false;
    }
    ESP_LOGI(TAG, "OTA completada correctamente; reiniciando");
    esp_restart(); // no vuelve
}
