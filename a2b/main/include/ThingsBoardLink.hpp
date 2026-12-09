#ifndef A2B_MAIN_THINGSBOARD_LINK_HPP
#define A2B_MAIN_THINGSBOARD_LINK_HPP

#include <cstddef>

// Shared attributes of the ThingsBoard device, over HTTPS with the device
// access token, using long polling (attributes/updates) so a new value
// arrives at once and the board can stay in light sleep while it waits:
//
//   - textAttribute ("frase"): text to show in Braille.
//   - firmwareAttribute ("fw_url"): URL of a new firmware (OTA).
//
// The values the attributes already have when the board starts are ignored
// (the text would be repeated, and the firmware installed again, after every
// reset); only later changes are handled.
namespace ThingsBoardLink {

// The strings must live for the whole program (e.g. menuconfig values).
struct Config {
    const char* server;            // "https://eu.thingsboard.cloud", no "/" at the end
    const char* token;             // device access token; "" disables the link
    const char* textAttribute;     // shared attribute with the text
    const char* firmwareAttribute; // shared attribute with the firmware URL
    std::size_t maxTextBytes;      // longer texts are dropped
};

// Receives each new text (not null-terminated). Called from the link task.
using TextHandler = void (*)(const char* text, std::size_t length);

// Receives each new firmware URL (null-terminated). Called from the link
// task, which can block in it while the firmware is downloaded.
using FirmwareUrlHandler = void (*)(const char* url);

// Starts the link in its own task. Call once Wi-Fi is connected.
bool start(const Config& config, TextHandler onText, FirmwareUrlHandler onFirmwareUrl);

}
#endif
