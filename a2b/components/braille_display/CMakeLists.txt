idf_component_register(
    SRCS "GpioLedDisplay.cpp"
    INCLUDE_DIRS "include"
    REQUIRES
        translator
        esp_driver_gpio
)
