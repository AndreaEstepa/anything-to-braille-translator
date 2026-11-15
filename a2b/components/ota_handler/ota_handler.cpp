#include "ota_handler.hpp"

#include "esp_crt_bundle.h"
#include "esp_err.h"
#include "esp_http_client.h"
#include "esp_https_ota.h"
#include "esp_log.h"
#include "esp_system.h"


static const char *TAG =
    "OTA_HANDLER";


bool OtaHandler::update(
    const char *firmwareUrl)
{
    if (
        firmwareUrl == nullptr
    ) {

        ESP_LOGE(
            TAG,
            "URL de firmware no valida"
        );

        return false;
    }


    ESP_LOGI(
        TAG,
        "================================"
    );

    ESP_LOGI(
        TAG,
        "INICIANDO OTA"
    );

    ESP_LOGI(
        TAG,
        "URL: %s",
        firmwareUrl
    );

    ESP_LOGI(
        TAG,
        "================================"
    );


    /*
     * Configuracion de la conexion HTTPS.
     */
    esp_http_client_config_t httpConfig = {};


    httpConfig.url =
        firmwareUrl;


    /*
     * Utilizamos el bundle de certificados
     * de ESP-IDF.
     *
     * De esta forma no dependemos de tener
     * un certificado de GitHub guardado
     * manualmente en el proyecto.
     */
    httpConfig.crt_bundle_attach =
        esp_crt_bundle_attach;


    httpConfig.timeout_ms =
        30000;


    httpConfig.keep_alive_enable =
        true;


    /*
     * No desactivamos la comprobacion
     * del nombre del certificado.
     */
    httpConfig.skip_cert_common_name_check =
        false;


    /*
     * Configuracion OTA.
     */
    esp_https_ota_config_t otaConfig = {};


    otaConfig.http_config =
        &httpConfig;


    /*
     * esp_https_ota se encarga de:
     *
     * - conectar por HTTPS
     * - descargar el .bin
     * - seleccionar ota_0 / ota_1
     * - escribir el firmware
     * - validar la imagen
     * - marcarla para el siguiente boot
     */
    esp_err_t result =
        esp_https_ota(
            &otaConfig
        );


    if (
        result != ESP_OK
    ) {

        ESP_LOGE(
            TAG,
            "OTA fallida: %s",
            esp_err_to_name(result)
        );


        return false;
    }


    ESP_LOGI(
        TAG,
        "OTA completada correctamente"
    );


    ESP_LOGI(
        TAG,
        "Reiniciando ESP32..."
    );


    /*
     * La nueva particion OTA ya esta
     * seleccionada como particion de boot.
     */
    esp_restart();


    return true;
}
