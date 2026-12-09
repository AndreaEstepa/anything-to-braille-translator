#include "ota_handler.hpp"

#include "esp_crt_bundle.h"
#include "esp_err.h"
#include "esp_http_client.h"
#include "esp_https_ota.h"
#include "esp_log.h"
#include "esp_system.h"
#include "esp_app_desc.h"
#include "cJSON.h"

#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <limits>

static const char *TAG =
    "OTA_HANDLER";

namespace {
constexpr char kLatestReleaseUrl[] =
    "https://api.github.com/repos/AndreaEstepa/anything-to-braille-translator/releases/latest";
constexpr char kFirmwareAssetName[] = "anything_to_braille.bin";
constexpr std::size_t kMaxReleaseResponseBytes = 16 * 1024;
constexpr std::size_t kFirmwareUrlCapacity = 512;

bool readLatestRelease(char *tag, std::size_t tagCapacity, char *firmwareUrl, std::size_t urlCapacity) {
    esp_http_client_config_t httpConfig = {};
    httpConfig.url = kLatestReleaseUrl;
    httpConfig.crt_bundle_attach = esp_crt_bundle_attach;
    httpConfig.timeout_ms = 15000;
    httpConfig.keep_alive_enable = true;
    httpConfig.skip_cert_common_name_check = false;
    httpConfig.user_agent = "anything-to-braille-esp32";

    esp_http_client_handle_t client = esp_http_client_init(&httpConfig);
    if (client == nullptr) {
        ESP_LOGE(TAG, "No se pudo crear el cliente HTTP para consultar GitHub");
        return false;
    }

    esp_err_t result = esp_http_client_set_header(client, "Accept", "application/vnd.github+json");
    if (result == ESP_OK) {
        result = esp_http_client_set_header(client, "X-GitHub-Api-Version", "2022-11-28");
    }
    if (result == ESP_OK) {
        result = esp_http_client_open(client, 0);
    }
    if (result != ESP_OK) {
        ESP_LOGE(TAG, "No se pudo conectar con GitHub: %s", esp_err_to_name(result));
        esp_http_client_cleanup(client);
        return false;
    }

    const int64_t contentLength = esp_http_client_fetch_headers(client);
    const int statusCode = esp_http_client_get_status_code(client);
    if (contentLength < 0 || statusCode != 200) {
        ESP_LOGW(TAG, "GitHub respondio HTTP %d al consultar Releases", statusCode);
        esp_http_client_close(client);
        esp_http_client_cleanup(client);
        return false;
    }
    if (contentLength > static_cast<int64_t>(kMaxReleaseResponseBytes)) {
        ESP_LOGE(TAG, "La respuesta de GitHub supera el limite permitido");
        esp_http_client_close(client);
        esp_http_client_cleanup(client);
        return false;
    }

    auto *response = static_cast<char *>(std::malloc(kMaxReleaseResponseBytes + 1));
    if (response == nullptr) {
        ESP_LOGE(TAG, "No hay memoria para leer la respuesta de GitHub");
        esp_http_client_close(client);
        esp_http_client_cleanup(client);
        return false;
    }

    std::size_t responseLength = 0;
    bool readFailed = false;
    while (responseLength <= kMaxReleaseResponseBytes) {
        const int capacity = static_cast<int>(kMaxReleaseResponseBytes + 1 - responseLength);
        const int bytesRead = esp_http_client_read(client, response + responseLength, capacity);
        if (bytesRead < 0) {
            readFailed = true;
            break;
        }
        if (bytesRead == 0) {
            break;
        }
        responseLength += static_cast<std::size_t>(bytesRead);
    }
    esp_http_client_close(client);
    esp_http_client_cleanup(client);

    if (readFailed || responseLength == 0 || responseLength > kMaxReleaseResponseBytes) {
        ESP_LOGE(TAG, "No se pudo leer una respuesta valida de GitHub");
        std::free(response);
        return false;
    }
    response[responseLength] = '\0';

    cJSON *release = cJSON_ParseWithLength(response, responseLength);
    std::free(response);
    if (release == nullptr) {
        ESP_LOGE(TAG, "La respuesta de GitHub no contiene JSON valido");
        return false;
    }

    bool foundAsset = false;
    const cJSON *tagItem = cJSON_GetObjectItemCaseSensitive(release, "tag_name");
    const cJSON *assets = cJSON_GetObjectItemCaseSensitive(release, "assets");
    if (cJSON_IsString(tagItem) && tagItem->valuestring != nullptr &&
        cJSON_IsArray(assets) &&
        strlcpy(tag, tagItem->valuestring, tagCapacity) < tagCapacity) {
        const cJSON *asset = nullptr;
        cJSON_ArrayForEach(asset, assets) {
            const cJSON *name = cJSON_GetObjectItemCaseSensitive(asset, "name");
            const cJSON *url = cJSON_GetObjectItemCaseSensitive(asset, "browser_download_url");
            if (cJSON_IsString(name) && cJSON_IsString(url) &&
                std::strcmp(name->valuestring, kFirmwareAssetName) == 0 &&
                strlcpy(firmwareUrl, url->valuestring, urlCapacity) < urlCapacity) {
                foundAsset = true;
                break;
            }
        }
    }
    cJSON_Delete(release);

    if (!foundAsset) {
        ESP_LOGW(TAG, "La ultima Release no contiene el archivo %s", kFirmwareAssetName);
    }
    return foundAsset;
}

bool parseVersion(const char *version, std::uint32_t values[3]) {
    if (version == nullptr) {
        return false;
    }
    if (*version == 'v' || *version == 'V') {
        ++version;
    }

    for (std::size_t part = 0; part < 3; ++part) {
        if (*version < '0' || *version > '9') {
            return false;
        }
        std::uint32_t value = 0;
        while (*version >= '0' && *version <= '9') {
            const std::uint32_t digit = static_cast<std::uint32_t>(*version - '0');
            if (value > (std::numeric_limits<std::uint32_t>::max() - digit) / 10) {
                return false;
            }
            value = value * 10 + digit;
            ++version;
        }
        values[part] = value;
        if (part < 2) {
            if (*version != '.') {
                return false;
            }
            ++version;
        } else if (*version != '\0') {
            return false;
        }
    }
    return true;
}

int compareVersions(const std::uint32_t left[3], const std::uint32_t right[3]) {
    for (std::size_t part = 0; part < 3; ++part) {
        if (left[part] != right[part]) {
            return left[part] < right[part] ? -1 : 1;
        }
    }
    return 0;
}
}

bool OtaHandler::checkForUpdate() {
    char latestTag[32] = {};
    char firmwareUrl[kFirmwareUrlCapacity] = {};
    if (!readLatestRelease(latestTag, sizeof(latestTag), firmwareUrl, sizeof(firmwareUrl))) {
        return false;
    }

    const esp_app_desc_t *appDescription = esp_app_get_description();
    std::uint32_t currentVersion[3] = {};
    std::uint32_t latestVersion[3] = {};
    if (appDescription == nullptr ||
        !parseVersion(appDescription->version, currentVersion) ||
        !parseVersion(latestTag, latestVersion)) {
        ESP_LOGW(TAG, "No se pudo comparar la version instalada con la Release %s", latestTag);
        return false;
    }

    ESP_LOGI(TAG, "Firmware instalado: %s; ultima Release: %s", appDescription->version, latestTag);
    const int comparison = compareVersions(currentVersion, latestVersion);
    if (comparison == 0) {
        ESP_LOGI(TAG, "El firmware ya esta actualizado");
        return true;
    }
    if (comparison > 0) {
        ESP_LOGI(TAG, "La version instalada es posterior a la ultima Release; no se actualiza");
        return true;
    }

    ESP_LOGI(TAG, "Nueva version disponible; iniciando actualizacion");
    return update(firmwareUrl);
}

bool OtaHandler::update(
    const char *firmwareUrl)
{
    if (
        firmwareUrl == nullptr
        || std::strncmp(firmwareUrl, "https://", 8) != 0
        || firmwareUrl[8] == '\0'
    ) {

        ESP_LOGE(
            TAG,
            "La URL del firmware debe ser HTTPS y no estar vacia"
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
