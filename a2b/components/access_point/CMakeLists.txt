idf_component_register(
    SRCS
        "access_point.cpp"
        "storage.cpp"
        "webportal.cpp"

    INCLUDE_DIRS
        "include"

    PRIV_REQUIRES
        esp_wifi
        esp_http_server
        spiffs
        esp_system
        esp_hw_support
)
