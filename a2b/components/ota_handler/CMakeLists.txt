idf_component_register(
    SRCS
        "ota_handler.cpp"

    INCLUDE_DIRS
        "include"

    PRIV_REQUIRES
        esp_app_format
        esp_https_ota
        esp_http_client
        json
        mbedtls
        esp_system
)
