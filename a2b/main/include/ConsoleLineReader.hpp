#ifndef A2B_MAIN_CONSOLE_LINE_READER_HPP
#define A2B_MAIN_CONSOLE_LINE_READER_HPP

#include <atomic>
#include <cstddef>
#include "LineEditor.hpp"

// Reads lines from the console UART with echo (editing rules: LineEditor).
class ConsoleLineReader {
public:
    bool init();

    // Blocks until a line is entered. line points to the null-terminated line
    // (without the line ending), valid until the next call. Lines longer than
    // LineEditor::kMaxBytes are reported in the log and skipped.
    void readLine(const char*& line, std::size_t& length);

    // While muted, readLine() ignores what is typed (no echo) and drops the
    // line in progress. Safe to call from any task.
    void setMuted(bool muted) { muted_.store(muted); }

    // Called for every byte received, typed while muted or not (e.g. to
    // restart the power saving idle count). Set it before readLine().
    void setOnByte(void (*onByte)()) { onByte_ = onByte; }

private:
    LineEditor editor_;
    std::atomic<bool> muted_{false};
    void (*onByte_)() = nullptr;
};
#endif
