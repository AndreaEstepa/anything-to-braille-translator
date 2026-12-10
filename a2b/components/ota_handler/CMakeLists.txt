idf_component_register(
    SRCS
        "ota_handler.cpp"

    INCLUDE_DIRS
        "include"

    PRIV_REQUIRES
        esp_https_ota
        esp_http_client
        mbedtls
        esp_system
        esp_app_format
)
