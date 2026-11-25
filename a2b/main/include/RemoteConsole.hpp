#ifndef A2B_MAIN_REMOTE_CONSOLE_HPP
#define A2B_MAIN_REMOTE_CONSOLE_HPP

#include <cstddef>
#include <cstdint>

// Serial monitor over Wi-Fi: a TCP server that mirrors the console output
// (ESP_LOG and ConsoleOutput) and accepts typed lines, so the board can run on
// batteries and still be watched from the PC:
//
//     idf.py -p socket://a2b.local:3333 monitor      (or: nc a2b.local 3333)
//
// One client at a time; a new connection replaces the previous one. On
// connect the last few KB of output are replayed (boot, Wi-Fi...).
namespace RemoteConsole {

using LineHandler = void (*)(const char* line, std::size_t length);

// Hooks ESP_LOG and ConsoleOutput so their output is also kept for the remote
// console. Call it as early as possible in app_main (nothing is sent until
// start()).
void init();

// Starts the TCP server and announces it by mDNS as "_a2b-monitor._tcp" (if
// mDNS is running); onLine receives each line typed remotely (without the
// line ending). Call once Wi-Fi is connected.
bool start(std::uint16_t port, LineHandler onLine);

// Mirrors text to the remote console only (non-blocking, thread-safe).
void write(const char* data, std::size_t length);

}

#endif
