idf_component_register(
    SRCS
        "app_main.cpp"
        "BraillePresenter.cpp"
        "ConsoleLineReader.cpp"
    INCLUDE_DIRS "include"
    REQUIRES
        translator
        braille_display
        esp_driver_uart
        nvs_flash
        wifi_sta
        access_point
        storage
)

spiffs_create_partition_image(
    storage
    ../storage
    FLASH_IN_PROJECT
)