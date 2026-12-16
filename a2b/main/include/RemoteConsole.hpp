#ifndef A2B_MAIN_REMOTE_CONSOLE_HPP
#define A2B_MAIN_REMOTE_CONSOLE_HPP

#include <cstddef>
#include <cstdint>
namespace RemoteConsole {

using LineHandler = void (*)(const char* line, std::size_t length);
void init();
bool start(std::uint16_t port, LineHandler onLine);
void write(const char* data, std::size_t length);
}
#endif