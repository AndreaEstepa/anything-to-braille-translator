#pragma once

#include <stddef.h>

namespace Storage
{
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
