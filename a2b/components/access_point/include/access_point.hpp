#pragma once

namespace AccessPoint
{
    // Starts the open configuration access point (SSID "espXXXX", APSTA mode),
    // the captive portal and the web portal at the access point address.
    // Requires the network stack and esp_wifi_init() (Network does it).
    // Creates the AP network interface itself.
    void start();
}
