#include "access_point.hpp"

#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "captive_dns.hpp"
#include "esp_err.h"
#include "esp_log.h"
#include "esp_mac.h"
#include "esp_netif.h"
#include "esp_wifi.h"
#include "sdkconfig.h"
#include "webportal.hpp"

static const char *TAG = "ACCESS_POINT";
static const char *AP_NETIF_KEY = "WIFI_AP_DEF";
static constexpr int AP_CHANNEL = CONFIG_ESP_WIFI_CHANNEL;
static constexpr int AP_MAX_CONNECTIONS = CONFIG_ESP_MAX_STA_CONN;

// URL of the portal ("http://192.168.4.1/"), built from the real address of
// the AP. The DHCP server and the web portal keep the pointer: it must live
// for the whole runtime.
static char portalUrl[32];

static void startWifiAp(char *ssid, size_t ssidSize)
{
    // SSID "espXXXX" with the end of the MAC, as in the practice statement.
    uint8_t mac[6];
    ESP_ERROR_CHECK(esp_read_mac(mac, ESP_MAC_WIFI_SOFTAP));
    snprintf(ssid, ssidSize, "esp%02X%02X", mac[4], mac[5]);

    // WiFi may be running from the failed station attempt (if not, the
    // error is ignored).
    esp_wifi_stop();

    // AP network interface: DHCP server and its IP address.
    if (esp_netif_get_handle_from_ifkey(AP_NETIF_KEY) == NULL) {
        esp_netif_create_default_wifi_ap();
    }

    wifi_config_t apConfig = {};
    strlcpy((char *)apConfig.ap.ssid, ssid, sizeof(apConfig.ap.ssid));
    apConfig.ap.ssid_len = strlen(ssid);
    apConfig.ap.channel = AP_CHANNEL;
    apConfig.ap.max_connection = AP_MAX_CONNECTIONS;
    apConfig.ap.authmode = WIFI_AUTH_OPEN; // open, as in the practice statement

    // APSTA: the user connects to the AP, and the STA part lets the web
    // portal scan the available networks.
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_APSTA));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_AP, &apConfig));
    ESP_ERROR_CHECK(esp_wifi_start());
}

// Captive portal: the DHCP server announces the portal URL (option 114) and
// the DNS answers any domain with the AP address, so the phone opens the
// configuration page by itself.
static void startCaptivePortal(esp_netif_t *apNetif, const esp_netif_ip_info_t &ipInfo)
{
    esp_netif_dhcps_stop(apNetif);
    esp_netif_dhcps_option(apNetif, ESP_NETIF_OP_SET, ESP_NETIF_CAPTIVEPORTAL_URI, portalUrl, strlen(portalUrl));
    esp_netif_dhcps_start(apNetif);

    if (!CaptiveDns::start(ipInfo.ip.addr)) {
        ESP_LOGW(TAG, "No se pudo iniciar el DNS del portal cautivo");
    }
}

void AccessPoint::start()
{
    char ssid[32];
    startWifiAp(ssid, sizeof(ssid));

    esp_netif_t *apNetif = esp_netif_get_handle_from_ifkey(AP_NETIF_KEY);
    esp_netif_ip_info_t ipInfo = {};
    const bool hasIp = apNetif != NULL && esp_netif_get_ip_info(apNetif, &ipInfo) == ESP_OK;
    if (hasIp) {
        snprintf(portalUrl, sizeof(portalUrl), "http://" IPSTR "/", IP2STR(&ipInfo.ip));
    } else {
        // Default address of the ESP-IDF access point.
        ESP_LOGW(TAG, "No se pudo obtener la IP del AP; portal cautivo desactivado");
        snprintf(portalUrl, sizeof(portalUrl), "http://192.168.4.1/");
    }

    ESP_LOGI(TAG, "================================");
    ESP_LOGI(TAG, "MODO CONFIGURACION");
    ESP_LOGI(TAG, "================================");
    ESP_LOGW(TAG, "Conectate a la red WiFi \"%s\" y abre %s", ssid, portalUrl);

    if (hasIp) {
        startCaptivePortal(apNetif, ipInfo);
    }
    WebPortal::start(portalUrl);
}
