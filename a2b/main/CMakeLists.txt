idf_component_register(
    SRCS "app_main.cpp"
    INCLUDE_DIRS "."
    REQUIRES
        translator
        esp_driver_uart
        nvs_flash
        wifi_sta
        access_point
        ota_handler
)

spiffs_create_partition_image(
    storage
    ../storage
    FLASH_IN_PROJECT
)