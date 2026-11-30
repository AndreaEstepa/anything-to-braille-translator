#ifndef A2B_MAIN_SERVER_DISCOVERY_HPP
#define A2B_MAIN_SERVER_DISCOVERY_HPP

#include <cstddef>

// Finds the PC server (ocr_service) on the local network with mDNS, so its IP
// does not have to be known or fixed: the server announces the service
// "_a2b._tcp" with its current IP, port and the WebSocket path (TXT "path").
namespace ServerDiscovery {

// Starts mDNS: the board answers as "a2b.local" and other modules can
// announce their services. Call once Wi-Fi is up, before using find().
bool init();

// Asks the network for the server. On success writes the WebSocket URI
// ("ws://192.168.1.37:8000/ws") and the address for the web page
// ("192.168.1.37:8000") and returns true.
bool find(char* uri, std::size_t uriSize, char* address, std::size_t addressSize);

}
#endif
