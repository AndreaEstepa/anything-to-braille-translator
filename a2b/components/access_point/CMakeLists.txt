idf_component_register(
    SRCS
        "access_point.cpp"
        "webportal.cpp"
        "captive_dns.cpp"

    INCLUDE_DIRS
        "include"

    PRIV_REQUIRES
        esp_wifi
        esp_netif
        lwip
        esp_http_server
        storage
        esp_system
        esp_hw_support
)
