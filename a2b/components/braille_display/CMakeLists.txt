idf_component_register(
    SRCS "GpioLedDisplay.cpp"
    INCLUDE_DIRS "include"
    REQUIRES
        braille_core
        esp_driver_gpio
)
