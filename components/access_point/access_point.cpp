#include "access_point.hpp"

#include "storage.hpp"
#include "webportal.hpp"

#include <stdio.h>
#include <stdint.h>
#include <string.h>

#include "esp_err.h"
#include "esp_log.h"
#include "esp_mac.h"
#include "esp_wifi.h"


static const char *TAG = "ACCESS_POINT";

static const int AP_CHANNEL = 1;
static const int AP_MAX_CONNECTIONS = 4;


void AccessPoint::start()
{
    /*
     * Montamos SPIFFS.
     *
     * Se utiliza para:
     *
     * /spiffs/index.html
     * /spiffs/wifi.conf
     */
    //Storage::init();


    /*
     * Obtener MAC del ESP32.
     */
    uint8_t mac[6];

    ESP_ERROR_CHECK(
        esp_read_mac(
            mac,
            ESP_MAC_WIFI_SOFTAP
        )
    );


    /*
     * El nombre del AP sera:
     *
     * espXXXX
     *
     * Igual que en la practica.
     */
    char apSsid[32];

    snprintf(
        apSsid,
        sizeof(apSsid),
        "esp%02X%02X",
        mac[4],
        mac[5]
    );


    /*
     * Si anteriormente se intento conectar
     * como STA, paramos WiFi antes de cambiar
     * al modo APSTA.
     *
     * Si todavia no estaba arrancado,
     * ignoramos el error.
     */
    esp_wifi_stop();


    /*
     * Configuracion del Access Point.
     */
    wifi_config_t apConfig = {};


    strlcpy(
        (char *)apConfig.ap.ssid,
        apSsid,
        sizeof(apConfig.ap.ssid)
    );


    apConfig.ap.ssid_len =
        strlen(apSsid);


    apConfig.ap.channel =
        AP_CHANNEL;


    apConfig.ap.max_connection =
        AP_MAX_CONNECTIONS;


    /*
     * AP abierto, igual que en la practica.
     */
    apConfig.ap.authmode =
        WIFI_AUTH_OPEN;


    /*
     * APSTA:
     *
     * AP:
     * el usuario se conecta al ESP32.
     *
     * STA:
     * permite escanear las redes WiFi
     * disponibles.
     */
    ESP_ERROR_CHECK(
        esp_wifi_set_mode(
            WIFI_MODE_APSTA
        )
    );


    ESP_ERROR_CHECK(
        esp_wifi_set_config(
            WIFI_IF_AP,
            &apConfig
        )
    );


    /*
     * esp_wifi_init() debe haber sido
     * ejecutado previamente por
     * wifi_handler o por main.
     */
    ESP_ERROR_CHECK(
        esp_wifi_start()
    );


    ESP_LOGI(
        TAG,
        "================================"
    );

    ESP_LOGI(
        TAG,
        "MODO CONFIGURACION"
    );

    ESP_LOGI(
        TAG,
        "================================"
    );


    ESP_LOGI(
        TAG,
        "SSID AP: %s",
        apSsid
    );


    ESP_LOGI(
        TAG,
        "Pagina web:"
    );


    ESP_LOGI(
        TAG,
        "http://192.168.4.1"
    );


    /*
     * Arrancar servidor HTTP.
     */
    WebPortal::start();
}
