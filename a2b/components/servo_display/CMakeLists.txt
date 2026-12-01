idf_component_register(
    SRCS "ServoCellDisplay.cpp"
    INCLUDE_DIRS "include"
    REQUIRES
        braille_core
        esp_driver_gpio
    PRIV_REQUIRES
        esp_driver_ledc
)
