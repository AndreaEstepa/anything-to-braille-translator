#pragma once

namespace AccessPoint
{
    // Starts the open configuration access point (SSID "espXXXX", APSTA mode),
    // the captive portal and the web portal at http://192.168.4.1.
    // Requires esp_netif_init(), the default event loop and esp_wifi_init()
    // (all done by WifiSta::init()). Creates the AP network interface itself.
    void start();
}
