idf_component_register(
    SRCS "wifi_sta.cpp"
    INCLUDE_DIRS "include"
    REQUIRES
        esp_wifi
        esp_event
        freertos
    PRIV_REQUIRES
        esp_netif
)
