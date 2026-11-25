#ifndef A2B_MAIN_CONSOLE_LINE_READER_HPP
#define A2B_MAIN_CONSOLE_LINE_READER_HPP

#include <atomic>
#include <cstddef>

// Reads lines from the console UART with echo and backspace support.
class ConsoleLineReader {
public:
    bool init();

    // Blocks until Enter. Writes a null-terminated line (without the line
    // ending) into buffer. Returns false if the line did not fit; the rest of
    // that line is discarded.
    bool readLine(char* buffer, std::size_t capacity, std::size_t& length);

    // Drops everything typed so far that has not been read yet. Only from the
    // task that calls readLine() (it takes the same UART lock).
    void discardPending();

    // While muted, readLine() ignores what is typed (no echo) and drops the
    // line in progress. Safe to call from any task.
    void setMuted(bool muted) { muted_.store(muted); }

private:
    // Terminal escape sequences (arrow keys, Supr, Inicio...) are dropped.
    enum class EscapeState { None, Escape, Sequence };
    bool consumeEscapeSequence(unsigned char byte);

    void echo(const char* text, std::size_t length);
    bool lastWasCarriageReturn_ = false;
    EscapeState escapeState_ = EscapeState::None;
    std::atomic<bool> muted_{false};
};
#endif
