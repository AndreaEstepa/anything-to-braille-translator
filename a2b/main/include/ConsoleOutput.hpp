#ifndef A2B_MAIN_CONSOLE_OUTPUT_HPP
#define A2B_MAIN_CONSOLE_OUTPUT_HPP

#include <cstddef>

// Text written to the console (stdout) can also be copied to a "mirror", such
// as the Wi-Fi monitor, without the writers knowing about it.
namespace ConsoleOutput {

// Receives a copy of everything written with consolePrintf(). Must not block.
using Mirror = void (*)(const char* data, std::size_t length);

void setMirror(Mirror mirror);

}

// printf to stdout and to the mirror, if any.
int consolePrintf(const char* format, ...) __attribute__((format(printf, 1, 2)));

#endif
