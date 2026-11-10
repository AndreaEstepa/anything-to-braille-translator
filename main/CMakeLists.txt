idf_component_register(
    SRCS "A2B.cpp"
    INCLUDE_DIRS "."
    REQUIRES wifi_sta
             nvs_flash
             access_point
	     ota_handler
    )
spiffs_create_partition_image(
    storage
    ../storage
    FLASH_IN_PROJECT
)
