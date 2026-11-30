#ifndef A2B_MAIN_NETWORK_HPP
#define A2B_MAIN_NETWORK_HPP

// Brings the board onto the Wi-Fi network, starting everything in order: NVS,
// network stack (netif, event loop, Wi-Fi driver), saved credentials and
// station mode. Without credentials, or if the connection fails, it
// starts the configuration access point and web portal instead (the portal
// restarts the board once new credentials are saved).
namespace Network {

// Returns true when connected as a station (it reconnects by itself if the
// network drops later); false when in configuration mode.
bool connectOrConfigure();

}
#endif
