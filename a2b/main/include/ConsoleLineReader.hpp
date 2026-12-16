#ifndef A2B_MAIN_CONSOLE_LINE_READER_HPP
#define A2B_MAIN_CONSOLE_LINE_READER_HPP

#include <atomic>
#include <cstddef>
#include "LineEditor.hpp"

class ConsoleLineReader {
public:
    bool init();
    void readLine(const char*& line, std::size_t& length);
    void setMuted(bool muted) { muted_.store(muted); }
    void setOnByte(void (*onByte)()) { onByte_ = onByte; }

private:
    LineEditor editor_;
    std::atomic<bool> muted_{false};
    void (*onByte_)() = nullptr;
};
#endif
