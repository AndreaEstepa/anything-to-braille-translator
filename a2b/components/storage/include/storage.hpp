#pragma once

#include <stddef.h>

namespace Storage
{
    // Maximum lengths of WiFi credentials (802.11 / WPA2), without the
    // null terminator. Buffers must be at least *_BUFFER_SIZE bytes.
    constexpr size_t MAX_SSID_LENGTH = 32;
    constexpr size_t MAX_PASSWORD_LENGTH = 64;
    constexpr size_t SSID_BUFFER_SIZE = MAX_SSID_LENGTH + 1;
    constexpr size_t PASSWORD_BUFFER_SIZE = MAX_PASSWORD_LENGTH + 1;

    // Mounts the SPIFFS partition at /spiffs (credentials and web portal files).
    void init();

    bool readWifiCredentials(
        char *ssid,
        size_t ssidSize,
        char *password,
        size_t passwordSize
    );

    bool saveWifiCredentials(
        const char *ssid,
        const char *password
    );
}
