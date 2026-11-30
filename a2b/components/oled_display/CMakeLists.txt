idf_component_register(
    SRCS "OledDisplay.cpp"
    INCLUDE_DIRS "include"
    REQUIRES
        braille_core
    PRIV_REQUIRES
        nopnop2002__ssd1306
        esp_driver_i2c
)
