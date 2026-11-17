#include "storage.hpp"

#include <stdio.h>
#include <string.h>

#include "esp_err.h"
#include "esp_log.h"
#include "esp_spiffs.h"


static const char *TAG = "STORAGE";

static const char *WIFI_CONFIG_FILE =
    "/spiffs/wifi.conf";


static void removeNewline(
    char *text)
{
    text[
        strcspn(
            text,
            "\r\n"
        )
    ] = '\0';
}


void Storage::init()
{
    esp_vfs_spiffs_conf_t config = {};

    config.base_path =
        "/spiffs";

    config.partition_label =
        "storage";

    config.max_files =
        5;

    config.format_if_mount_failed =
        true;


    ESP_ERROR_CHECK(
        esp_vfs_spiffs_register(
            &config
        )
    );


    size_t total = 0;
    size_t used = 0;


    ESP_ERROR_CHECK(
        esp_spiffs_info(
            "storage",
            &total,
            &used
        )
    );


    ESP_LOGI(
        TAG,
        "SPIFFS total=%u bytes, usados=%u bytes",
        (unsigned int)total,
        (unsigned int)used
    );
}


bool Storage::readWifiCredentials(
    char *ssid,
    size_t ssidSize,
    char *password,
    size_t passwordSize)
{
    FILE *file =
        fopen(
            WIFI_CONFIG_FILE,
            "r"
        );


    if (
        file == NULL
    ) {

        ESP_LOGW(
            TAG,
            "No existe %s",
            WIFI_CONFIG_FILE
        );

        return false;
    }


    char line[128];


    ssid[0] = '\0';
    password[0] = '\0';


    while (
        fgets(
            line,
            sizeof(line),
            file
        ) != NULL
    ) {

        removeNewline(
            line
        );


        if (
            strncmp(
                line,
                "SSID=",
                5
            ) == 0
        ) {

            strlcpy(
                ssid,
                line + 5,
                ssidSize
            );
        }

        else if (
            strncmp(
                line,
                "PASSWORD=",
                9
            ) == 0
        ) {

            strlcpy(
                password,
                line + 9,
                passwordSize
            );
        }
    }


    fclose(file);


    if (
        strlen(ssid) == 0
    ) {

        ESP_LOGW(
            TAG,
            "wifi.conf no contiene SSID"
        );

        return false;
    }


    ESP_LOGI(
        TAG,
        "SSID leido del fichero: %s",
        ssid
    );


    return true;
}


bool Storage::saveWifiCredentials(
    const char *ssid,
    const char *password)
{
    FILE *file =
        fopen(
            WIFI_CONFIG_FILE,
            "w"
        );


    if (
        file == NULL
    ) {

        ESP_LOGE(
            TAG,
            "No se puede escribir %s",
            WIFI_CONFIG_FILE
        );

        return false;
    }


    fprintf(
        file,
        "SSID=%s\n",
        ssid
    );


    fprintf(
        file,
        "PASSWORD=%s\n",
        password
    );


    fclose(file);


    ESP_LOGI(
        TAG,
        "Credenciales WiFi guardadas"
    );


    return true;
}
