#ifndef A2B_MAIN_LINE_EDITOR_HPP
#define A2B_MAIN_LINE_EDITOR_HPP

#include <cstddef>

// Builds a typed line byte by byte, shared by the serial console and the
// Wi-Fi monitor. It does no I/O: feed() says what happened and the caller
// echoes it. Rules:
//   - CR, LF or CRLF end the line;
//   - backspace / Supr erase the last UTF-8 character;
//   - terminal escape sequences (arrows, Supr, Inicio...) are dropped;
//   - other control characters are ignored;
//   - a line longer than kMaxBytes is reported as LineTooLong when it ends.
class LineEditor {
public:
    static constexpr std::size_t kMaxBytes = 128;
    // Error to log after a LineTooLong event (same text for every console).
    static constexpr char kTooLongMessage[] = "Input line exceeds 128 UTF-8 bytes";

    enum class Event {
        None,        // nothing to echo
        Echo,        // byte added to the line: echo it
        Erase,       // last character erased: echo "\b \b"
        Line,        // line complete: echo "\r\n", read it with line()
        LineTooLong, // line complete but it did not fit (it is lost)
    };

    Event feed(unsigned char byte);

    // The line after a Line event (null-terminated, without the line ending).
    // Valid until the next feed().
    const char* line() const { return buffer_; }
    std::size_t length() const { return length_; }

    // Drops the line in progress.
    void reset();

private:
    enum class Escape { None, Started, Sequence };
    bool consumeEscape(unsigned char byte);

    char buffer_[kMaxBytes + 1] = {};
    std::size_t length_ = 0;
    bool overflow_ = false;
    bool complete_ = false;
    bool lastWasCarriageReturn_ = false;
    Escape escape_ = Escape::None;
};
#endif
