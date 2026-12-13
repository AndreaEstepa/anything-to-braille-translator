#ifndef A2B_MAIN_PC_LINK_HPP
#define A2B_MAIN_PC_LINK_HPP

#include <cstddef>

// WebSocket link with the PC server (ocr_service). Finds the server by mDNS
// (ServerDiscovery) or uses a fallback URI, keeps the connection alive and
// looks the server up again when it is lost (e.g. new DHCP address).
//
// Protocol: the server sends texts to show; the board answers "BUSY" when it
// starts showing one and "READY" when it finishes.
namespace PcLink {

// Receives each complete text message (not null-terminated). Called from the
// WebSocket client task: it must not block.
using TextHandler = void (*)(const char* text, std::size_t length);

// Starts the link in its own task. Call once Wi-Fi is connected and mDNS is
// started (ServerDiscovery::init()). maxTextBytes: longer messages are dropped.
// fallbackUri ("ws://192.168.1.37:8000/ws"): tried when mDNS finds nothing;
// it must live for the whole program (e.g. a menuconfig value).
bool start(TextHandler onText, std::size_t maxTextBytes, const char* fallbackUri);

// Sends a status ("BUSY"/"READY") if connected; otherwise does nothing.
void sendStatus(const char* status);

// Copies the server address for the web page ("192.168.1.37:8000"), or "" if
// not connected. Returns a counter that changes every time the address does.
unsigned serverAddress(char* address, std::size_t size);

}
#endif
