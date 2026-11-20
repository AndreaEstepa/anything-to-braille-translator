idf_component_register(
    SRCS "OledDisplay.cpp"
    INCLUDE_DIRS "include"
    REQUIRES
        translator
    PRIV_REQUIRES
        nopnop2002__ssd1306
        esp_driver_i2c
)
