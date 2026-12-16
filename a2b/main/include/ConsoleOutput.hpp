#ifndef A2B_MAIN_CONSOLE_OUTPUT_HPP
#define A2B_MAIN_CONSOLE_OUTPUT_HPP

#include <cstddef>
namespace ConsoleOutput {

using Mirror = void (*)(const char* data, std::size_t length);

void setMirror(Mirror mirror);

}

int consolePrintf(const char* format, ...) __attribute__((format(printf, 1, 2)));
#endif