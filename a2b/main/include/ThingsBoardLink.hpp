#ifndef A2B_MAIN_THINGSBOARD_LINK_HPP
#define A2B_MAIN_THINGSBOARD_LINK_HPP

#include <cstddef>
namespace ThingsBoardLink {
struct Config {
    const char* server;
    const char* token;
    const char* textAttribute;
    const char* firmwareAttribute;
    std::size_t maxTextBytes;
};

using TextHandler = void (*)(const char* text, std::size_t length);
using FirmwareUrlHandler = void (*)(const char* url);
bool start(const Config& config, TextHandler onText, FirmwareUrlHandler onFirmwareUrl);
}
#endif