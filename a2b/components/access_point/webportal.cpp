#include "webportal.hpp"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "esp_err.h"
#include "esp_http_server.h"
#include "esp_log.h"
#include "esp_system.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "storage.hpp"

static const char *TAG = "WEB_PORTAL";
static const char *HTML_FILE = "/spiffs/index.html";
static constexpr size_t MAX_FORM_BYTES = 512;

static const char *redirectUrl = NULL;

/* ============================================================
   URL ENCODING
   ============================================================ */

static int hexValue(char c)
{
    if (c >= '0' && c <= '9') {
        return c - '0';
    }
    if (c >= 'a' && c <= 'f') {
        return c - 'a' + 10;
    }
    if (c >= 'A' && c <= 'F') {
        return c - 'A' + 10;
    }
    return -1;
}

// Decodes the application/x-www-form-urlencoded value src[0..srcLength)
// into dst (always null-terminated, truncated to dstSize - 1 bytes).
static void urlDecode(char *dst, size_t dstSize, const char *src, size_t srcLength)
{
    size_t si = 0;
    size_t di = 0;
    while (si < srcLength && di + 1 < dstSize) {
        if (src[si] == '+') {
            dst[di++] = ' ';
            si++;
        } else if (src[si] == '%' && si + 2 < srcLength && hexValue(src[si + 1]) >= 0 && hexValue(src[si + 2]) >= 0) {
            dst[di++] = (char)((hexValue(src[si + 1]) << 4) | hexValue(src[si + 2]));
            si += 3;
        } else {
            dst[di++] = src[si++];
        }
    }
    dst[di] = '\0';
}

// Finds key in an urlencoded body ("a=1&b=2") and decodes its value into
// output. The value is decoded straight from the body, so long values with
// many %XX escapes (e.g. a 64-char password full of symbols) are not cut.
static bool getFormValue(const char *body, const char *key, char *output, size_t outputSize)
{
    const size_t keyLen = strlen(key);
    const char *current = body;
    while (*current != '\0') {
        const char *end = strchr(current, '&');
        const size_t length = (end != NULL) ? (size_t)(end - current) : strlen(current);
        if (length > keyLen && strncmp(current, key, keyLen) == 0 && current[keyLen] == '=') {
            urlDecode(output, outputSize, current + keyLen + 1, length - keyLen - 1);
            return true;
        }
        if (end == NULL) {
            break;
        }
        current = end + 1;
    }
    return false;
}

/* ============================================================
   GET /
   ============================================================ */

static esp_err_t rootGetHandler(httpd_req_t *req)
{
    FILE *file = fopen(HTML_FILE, "r");
    if (file == NULL) {
        ESP_LOGE(TAG, "No se encuentra %s", HTML_FILE);
        httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "index.html no encontrado");
        return ESP_FAIL;
    }

    httpd_resp_set_type(req, "text/html; charset=utf-8");
    char buffer[512];
    size_t readBytes;
    while ((readBytes = fread(buffer, 1, sizeof(buffer), file)) > 0) {
        const esp_err_t ret = httpd_resp_send_chunk(req, buffer, readBytes);
        if (ret != ESP_OK) {
            fclose(file);
            return ret;
        }
    }
    fclose(file);
    httpd_resp_send_chunk(req, NULL, 0);
    return ESP_OK;
}

/* ============================================================
   GET /scan
   ============================================================ */

// The scan is done only once, when the portal starts and before any client
// connects: scanning with a client connected makes the AP change channel and
// the phone loses the page.
static constexpr uint16_t MAX_SCAN_RECORDS = 20;
static char scanResults[MAX_SCAN_RECORDS * 33 + 1];

static void scanNetworks()
{
    scanResults[0] = '\0';
    ESP_LOGI(TAG, "Escaneando redes WiFi...");

    wifi_scan_config_t scanConfig = {};
    esp_err_t ret = esp_wifi_scan_start(&scanConfig, true);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Error en scan: %s", esp_err_to_name(ret));
        return;
    }

    wifi_ap_record_t *records = (wifi_ap_record_t *)calloc(MAX_SCAN_RECORDS, sizeof(wifi_ap_record_t));
    if (records == NULL) {
        esp_wifi_clear_ap_list();
        return;
    }
    uint16_t number = MAX_SCAN_RECORDS;
    ret = esp_wifi_scan_get_ap_records(&number, records);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Error leyendo el scan: %s", esp_err_to_name(ret));
        free(records);
        return;
    }

    // One SSID per line, without hidden networks or repeated names.
    for (uint16_t i = 0; i < number; i++) {
        const char *ssid = (const char *)records[i].ssid;
        bool duplicated = strlen(ssid) == 0;
        for (uint16_t j = 0; j < i && !duplicated; j++) {
            duplicated = strcmp(ssid, (const char *)records[j].ssid) == 0;
        }
        if (!duplicated) {
            strlcat(scanResults, ssid, sizeof(scanResults));
            strlcat(scanResults, "\n", sizeof(scanResults));
        }
    }
    free(records);
    ESP_LOGI(TAG, "%u redes encontradas", number);
}

static esp_err_t scanGetHandler(httpd_req_t *req)
{
    httpd_resp_set_type(req, "text/plain; charset=utf-8");
    return httpd_resp_sendstr(req, scanResults);
}

/* ============================================================
   CAPTIVE PORTAL: any other URL -> main page
   ============================================================ */

static esp_err_t notFoundHandler(httpd_req_t *req, httpd_err_code_t)
{
    httpd_resp_set_status(req, "302 Found");
    httpd_resp_set_hdr(req, "Location", redirectUrl);
    // iOS needs some content in the response to detect the portal.
    httpd_resp_sendstr(req, "Redirigiendo al portal de configuracion");
    return ESP_OK;
}

/* ============================================================
   POST /connect
   ============================================================ */

static const char *SAVED_PAGE =
    "<!DOCTYPE html><html lang=\"es\"><head><meta charset=\"UTF-8\">"
    "<meta name=\"viewport\" content=\"width=device-width, initial-scale=1.0\">"
    "<title>ESP32</title></head><body>"
    "<h2>Credenciales guardadas</h2>"
    "<p>El ESP32 se reiniciara e intentara conectarse.</p>"
    "</body></html>";

// Reads the whole request body into a new null-terminated buffer (free() it).
static char *receiveBody(httpd_req_t *req)
{
    char *body = (char *)calloc(1, req->content_len + 1);
    if (body == NULL) {
        return NULL;
    }
    size_t received = 0;
    while (received < req->content_len) {
        const int ret = httpd_req_recv(req, body + received, req->content_len - received);
        if (ret == HTTPD_SOCK_ERR_TIMEOUT) {
            continue;
        }
        if (ret <= 0) {
            free(body);
            return NULL;
        }
        received += ret;
    }
    return body;
}

static esp_err_t connectPostHandler(httpd_req_t *req)
{
    if (req->content_len == 0 || req->content_len > MAX_FORM_BYTES) {
        httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Peticion incorrecta");
        return ESP_FAIL;
    }
    char *body = receiveBody(req);
    if (body == NULL) {
        httpd_resp_send_500(req);
        return ESP_FAIL;
    }

    char ssid[Storage::SSID_BUFFER_SIZE] = {0};
    char password[Storage::PASSWORD_BUFFER_SIZE] = {0};
    const bool hasSsid = getFormValue(body, "ssid", ssid, sizeof(ssid));
    getFormValue(body, "password", password, sizeof(password));
    free(body);

    if (!hasSsid || strlen(ssid) == 0) {
        httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "SSID vacio");
        return ESP_FAIL;
    }
    ESP_LOGI(TAG, "SSID recibido: %s", ssid);
    if (!Storage::saveWifiCredentials(ssid, password)) {
        httpd_resp_send_500(req);
        return ESP_FAIL;
    }

    httpd_resp_set_type(req, "text/html; charset=utf-8");
    httpd_resp_sendstr(req, SAVED_PAGE);
    // Give the page time to reach the phone, then boot with the new network.
    vTaskDelay(pdMS_TO_TICKS(1000));
    esp_restart();
    return ESP_OK;
}

/* ============================================================
   HTTP SERVER
   ============================================================ */

void WebPortal::start(const char *portalUrl)
{
    redirectUrl = portalUrl;
    Storage::init(); // index.html and the credentials live there
    scanNetworks();

    // The connectivity checks of the phone produce many invalid requests;
    // do not fill the log with them.
    esp_log_level_set("httpd_uri", ESP_LOG_ERROR);
    esp_log_level_set("httpd_txrx", ESP_LOG_ERROR);
    esp_log_level_set("httpd_parse", ESP_LOG_ERROR);

    httpd_handle_t server = NULL;
    httpd_config_t config = HTTPD_DEFAULT_CONFIG();
    // Leave a free socket for the captive portal DNS and recycle old
    // connections when the phone opens many at once.
    config.max_open_sockets = 6;
    config.lru_purge_enable = true;
    ESP_ERROR_CHECK(httpd_start(&server, &config));

    static const httpd_uri_t uris[] = {
        {.uri = "/", .method = HTTP_GET, .handler = rootGetHandler, .user_ctx = NULL},
        {.uri = "/scan", .method = HTTP_GET, .handler = scanGetHandler, .user_ctx = NULL},
        {.uri = "/connect", .method = HTTP_POST, .handler = connectPostHandler, .user_ctx = NULL},
    };
    for (const httpd_uri_t &uri : uris) {
        ESP_ERROR_CHECK(httpd_register_uri_handler(server, &uri));
    }
    ESP_ERROR_CHECK(httpd_register_err_handler(server, HTTPD_404_NOT_FOUND, notFoundHandler));
    ESP_LOGI(TAG, "Servidor HTTP iniciado en %s", redirectUrl);
}
