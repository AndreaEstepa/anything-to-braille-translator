#include "webportal.hpp"

#include "storage.hpp"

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


static const char *TAG =
    "WEB_PORTAL";


static const char *HTML_FILE =
    "/spiffs/index.html";


/* ============================================================
   URL
   ============================================================ */

static int hexValue(
    const char c)
{
    if (
        c >= '0' &&
        c <= '9'
    ) {

        return c - '0';
    }


    if (
        c >= 'a' &&
        c <= 'f'
    ) {

        return c - 'a' + 10;
    }


    if (
        c >= 'A' &&
        c <= 'F'
    ) {

        return c - 'A' + 10;
    }


    return -1;
}


static void urlDecode(
    char *dst,
    const size_t dstSize,
    const char *src)
{
    size_t di = 0;


    while (
        *src != '\0' &&
        di + 1 < dstSize
    ) {

        if (
            *src == '+'
        ) {

            dst[di++] = ' ';

            src++;

        }

        else if (
            *src == '%' &&
            src[1] != '\0' &&
            src[2] != '\0'
        ) {

            int high =
                hexValue(
                    src[1]
                );


            int low =
                hexValue(
                    src[2]
                );


            if (
                high >= 0 &&
                low >= 0
            ) {

                dst[di++] =
                    (char)(
                        (high << 4) |
                        low
                    );


                src += 3;

            }

            else {

                dst[di++] =
                    *src++;
            }

        }

        else {

            dst[di++] =
                *src++;
        }
    }


    dst[di] = '\0';
}


/* ============================================================
   FORMULARIO
   ============================================================ */

static bool getFormValue(
    const char *body,
    const char *key,
    char *output,
    const size_t outputSize)
{
    const size_t keyLen =
        strlen(key);


    const char *current =
        body;


    while (
        *current != '\0'
    ) {

        const char *end =
            strchr(
                current,
                '&'
            );


        size_t length;


        if (
            end != NULL
        ) {

            length =
                (size_t)(
                    end - current
                );

        }

        else {

            length =
                strlen(current);
        }


        if (
            length > keyLen &&
            strncmp(
                current,
                key,
                keyLen
            ) == 0 &&
            current[keyLen] == '='
        ) {

            const char *value =
                current
                + keyLen
                + 1;


            size_t valueLen =
                length
                - keyLen
                - 1;


            char encoded[128];


            if (
                valueLen >=
                sizeof(encoded)
            ) {

                valueLen =
                    sizeof(encoded)
                    - 1;
            }


            memcpy(
                encoded,
                value,
                valueLen
            );


            encoded[
                valueLen
            ] = '\0';


            urlDecode(
                output,
                outputSize,
                encoded
            );


            return true;
        }


        if (
            end == NULL
        ) {

            break;
        }


        current =
            end + 1;
    }


    return false;
}


/* ============================================================
   GET /
   ============================================================ */

static esp_err_t rootGetHandler(
    httpd_req_t *req)
{
    FILE *file =
        fopen(
            HTML_FILE,
            "r"
        );


    if (
        file == NULL
    ) {

        ESP_LOGE(
            TAG,
            "No se encuentra %s",
            HTML_FILE
        );


        httpd_resp_send_err(
            req,
            HTTPD_500_INTERNAL_SERVER_ERROR,
            "index.html no encontrado"
        );


        return ESP_FAIL;
    }


    httpd_resp_set_type(
        req,
        "text/html; charset=utf-8"
    );


    char buffer[512];

    size_t readBytes;


    while (
        (
            readBytes =
                fread(
                    buffer,
                    1,
                    sizeof(buffer),
                    file
                )
        ) > 0
    ) {

        esp_err_t ret =
            httpd_resp_send_chunk(
                req,
                buffer,
                readBytes
            );


        if (
            ret != ESP_OK
        ) {

            fclose(file);

            return ret;
        }
    }


    fclose(file);


    httpd_resp_send_chunk(
        req,
        NULL,
        0
    );


    return ESP_OK;
}


/* ============================================================
   GET /scan
   ============================================================ */

static esp_err_t scanGetHandler(
    httpd_req_t *req)
{
    ESP_LOGI(
        TAG,
        "Escaneando redes WiFi..."
    );


    wifi_scan_config_t scanConfig = {};

    scanConfig.ssid =
        NULL;

    scanConfig.bssid =
        NULL;

    scanConfig.channel =
        0;

    scanConfig.show_hidden =
        false;


    esp_err_t ret =
        esp_wifi_scan_start(
            &scanConfig,
            true
        );


    if (
        ret != ESP_OK
    ) {

        ESP_LOGE(
            TAG,
            "Error en scan: %s",
            esp_err_to_name(ret)
        );


        httpd_resp_send_err(
            req,
            HTTPD_500_INTERNAL_SERVER_ERROR,
            "No se pudo escanear"
        );


        return ret;
    }


    uint16_t number = 0;


    ESP_ERROR_CHECK(
        esp_wifi_scan_get_ap_num(
            &number
        )
    );


    ESP_LOGI(
        TAG,
        "%u redes encontradas",
        number
    );


    httpd_resp_set_type(
        req,
        "text/plain; charset=utf-8"
    );


    if (
        number == 0
    ) {

        httpd_resp_send(
            req,
            "",
            0
        );


        return ESP_OK;
    }


    wifi_ap_record_t *records =
        (wifi_ap_record_t *)calloc(
            number,
            sizeof(wifi_ap_record_t)
        );


    if (
        records == NULL
    ) {

        httpd_resp_send_500(
            req
        );


        return ESP_ERR_NO_MEM;
    }


    ESP_ERROR_CHECK(
        esp_wifi_scan_get_ap_records(
            &number,
            records
        )
    );


    for (
        uint16_t i = 0;
        i < number;
        i++
    ) {

        const char *ssid =
            (const char *)
            records[i].ssid;


        if (
            strlen(ssid) == 0
        ) {

            continue;
        }


        httpd_resp_sendstr_chunk(
            req,
            ssid
        );


        httpd_resp_sendstr_chunk(
            req,
            "\n"
        );
    }


    httpd_resp_sendstr_chunk(
        req,
        NULL
    );


    free(records);


    return ESP_OK;
}


/* ============================================================
   POST /connect
   ============================================================ */

static esp_err_t connectPostHandler(
    httpd_req_t *req)
{
    if (
        req->content_len <= 0 ||
        req->content_len > 512
    ) {

        httpd_resp_send_err(
            req,
            HTTPD_400_BAD_REQUEST,
            "Peticion incorrecta"
        );


        return ESP_FAIL;
    }


    char *body =
        (char *)calloc(
            1,
            req->content_len + 1
        );


    if (
        body == NULL
    ) {

        httpd_resp_send_500(
            req
        );


        return ESP_ERR_NO_MEM;
    }


    int received = 0;


    while (
        received <
        req->content_len
    ) {

        int ret =
            httpd_req_recv(
                req,
                body + received,
                req->content_len - received
            );


        if (
            ret ==
            HTTPD_SOCK_ERR_TIMEOUT
        ) {

            continue;
        }


        if (
            ret <= 0
        ) {

            free(body);

            return ESP_FAIL;
        }


        received += ret;
    }


    body[
        req->content_len
    ] = '\0';


    char ssid[33] = {0};

    char password[65] = {0};


    bool hasSsid =
        getFormValue(
            body,
            "ssid",
            ssid,
            sizeof(ssid)
        );


    getFormValue(
        body,
        "password",
        password,
        sizeof(password)
    );


    free(body);


    if (
        !hasSsid ||
        strlen(ssid) == 0
    ) {

        httpd_resp_send_err(
            req,
            HTTPD_400_BAD_REQUEST,
            "SSID vacio"
        );


        return ESP_FAIL;
    }


    ESP_LOGI(
        TAG,
        "SSID recibido: %s",
        ssid
    );


    if (
        !Storage::saveWifiCredentials(
            ssid,
            password
        )
    ) {

        httpd_resp_send_500(
            req
        );


        return ESP_FAIL;
    }


    httpd_resp_set_type(
        req,
        "text/html; charset=utf-8"
    );


    httpd_resp_sendstr(
        req,

        "<!DOCTYPE html>"

        "<html lang=\"es\">"

        "<head>"

        "<meta charset=\"UTF-8\">"

        "<meta name=\"viewport\" "
        "content=\"width=device-width, initial-scale=1.0\">"

        "<title>ESP32</title>"

        "</head>"

        "<body>"

        "<h2>"
        "Credenciales guardadas"
        "</h2>"

        "<p>"
        "El ESP32 se reiniciara "
        "e intentara conectarse."
        "</p>"

        "</body>"

        "</html>"
    );


    vTaskDelay(
        pdMS_TO_TICKS(
            1000
        )
    );


    esp_restart();


    return ESP_OK;
}


/* ============================================================
   SERVIDOR HTTP
   ============================================================ */

void WebPortal::start()
{
    httpd_handle_t server =
        NULL;


    httpd_config_t config =
        HTTPD_DEFAULT_CONFIG();


    ESP_ERROR_CHECK(
        httpd_start(
            &server,
            &config
        )
    );


    static httpd_uri_t rootUri = {};

    rootUri.uri =
        "/";

    rootUri.method =
        HTTP_GET;

    rootUri.handler =
        rootGetHandler;

    rootUri.user_ctx =
        NULL;


    static httpd_uri_t scanUri = {};

    scanUri.uri =
        "/scan";

    scanUri.method =
        HTTP_GET;

    scanUri.handler =
        scanGetHandler;

    scanUri.user_ctx =
        NULL;


    static httpd_uri_t connectUri = {};

    connectUri.uri =
        "/connect";

    connectUri.method =
        HTTP_POST;

    connectUri.handler =
        connectPostHandler;

    connectUri.user_ctx =
        NULL;


    ESP_ERROR_CHECK(
        httpd_register_uri_handler(
            server,
            &rootUri
        )
    );


    ESP_ERROR_CHECK(
        httpd_register_uri_handler(
            server,
            &scanUri
        )
    );


    ESP_ERROR_CHECK(
        httpd_register_uri_handler(
            server,
            &connectUri
        )
    );


    ESP_LOGI(
        TAG,
        "Servidor HTTP iniciado"
    );
}
