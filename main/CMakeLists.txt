idf_component_register(
    SRCS "reto3_main.c"
    INCLUDE_DIRS "."
    PRIV_REQUIRES
        esp_adc
        esp_driver_gpio
        esp_wifi
        esp_event
        esp_netif
        nvs_flash
        esp_http_server
        spiffs
)

spiffs_create_partition_image(
    storage
    ../storage
    FLASH_IN_PROJECT
)
