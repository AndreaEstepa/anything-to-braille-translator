idf_component_register(
    SRCS "A2B.cpp"
    INCLUDE_DIRS "."
    REQUIRES wifi_sta
             nvs_flash
             esp_log
    )
