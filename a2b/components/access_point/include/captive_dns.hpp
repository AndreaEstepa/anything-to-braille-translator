#pragma once

#include <stdint.h>

// Minimal DNS server for the configuration access point: answers every
// A query with the access point address so that the phone/PC opens the
// web portal (captive portal) whatever URL it tries.
namespace CaptiveDns
{
    // ipAddress in network byte order (esp_netif_ip_info_t::ip.addr).
    bool start(uint32_t ipAddress);
}
