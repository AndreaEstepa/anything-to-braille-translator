#include "access_point.hpp"

#include "webportal.hpp"
#include "captive_dns.hpp"

#include <stdio.h>
#include <stdint.h>
#include <string.h>

#include "esp_err.h"
#include "esp_log.h"
#include "esp_mac.h"
#include "esp_netif.h"
#include "esp_wifi.h"
#include "sdkconfig.h"


static const char *TAG = "ACCESS_POINT";

static constexpr int AP_CHANNEL = CONFIG_ESP_WIFI_CHANNEL;
static constexpr int AP_MAX_CONNECTIONS = CONFIG_ESP_MAX_STA_CONN;


/*
 * Portal cautivo: el DHCP anuncia la URL del portal (opcion 114) y el DNS
 * responde con la IP del AP a cualquier dominio, asi el movil abre la
 * pagina de configuracion automaticamente.
 */
static void startCaptivePortal()
{
    esp_netif_t *apNetif = esp_netif_get_handle_from_ifkey("WIFI_AP_DEF");
    esp_netif_ip_info_t ipInfo = {};

    if (apNetif == NULL || esp_netif_get_ip_info(apNetif, &ipInfo) != ESP_OK) {
        ESP_LOGW(TAG, "No se pudo obtener la IP del AP; portal cautivo desactivado");
        return;
    }

    // El servidor DHCP guarda el puntero: debe vivir siempre.
    static char portalUri[32];
    snprintf(portalUri, sizeof(portalUri), "http://" IPSTR, IP2STR(&ipInfo.ip));

    esp_netif_dhcps_stop(apNetif);
    esp_netif_dhcps_option(apNetif, ESP_NETIF_OP_SET, ESP_NETIF_CAPTIVEPORTAL_URI, portalUri, strlen(portalUri));
    esp_netif_dhcps_start(apNetif);

    if (!CaptiveDns::start(ipInfo.ip.addr)) {
        ESP_LOGW(TAG, "No se pudo iniciar el DNS del portal cautivo");
    }
}


void AccessPoint::start()
{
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
     * Interfaz de red del AP (DHCP server, IP 192.168.4.1).
     */
    if (esp_netif_get_handle_from_ifkey("WIFI_AP_DEF") == NULL) {
        esp_netif_create_default_wifi_ap();
    }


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

    ESP_LOGW(
        TAG,
        "Conectate a la red WiFi \"%s\" y abre http://192.168.4.1",
        apSsid
    );


    startCaptivePortal();


    /*
     * Arrancar servidor HTTP.
     */
    WebPortal::start();
}
