#include "ConsoleOutput.hpp"

#include <atomic>
#include <cstdarg>
#include <cstdio>

namespace {
std::atomic<ConsoleOutput::Mirror> s_mirror{nullptr};
}

namespace ConsoleOutput {

void setMirror(Mirror mirror) {
    s_mirror.store(mirror);
}

}

int consolePrintf(const char* format, ...) {
    char text[256];
    va_list args;
    va_start(args, format);
    const int n = std::vsnprintf(text, sizeof(text), format, args);
    va_end(args);
    if (n <= 0)
        return n;
    const std::size_t length = static_cast<std::size_t>(n) < sizeof(text) ? static_cast<std::size_t>(n) : sizeof(text) - 1;
    std::fwrite(text, 1, length, stdout);
    std::fflush(stdout);
    if (const ConsoleOutput::Mirror mirror = s_mirror.load())
        mirror(text, length);
    return n;
}
