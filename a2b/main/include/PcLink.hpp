#ifndef A2B_MAIN_PC_LINK_HPP
#define A2B_MAIN_PC_LINK_HPP
#include <cstddef>

namespace PcLink {
using TextHandler = void (*)(const char* text, std::size_t length);
bool start(TextHandler onText, std::size_t maxTextBytes, const char* fallbackUri);
void sendStatus(const char* status);
unsigned serverAddress(char* address, std::size_t size);
}
#endif