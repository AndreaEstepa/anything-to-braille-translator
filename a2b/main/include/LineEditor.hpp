#ifndef A2B_MAIN_LINE_EDITOR_HPP
#define A2B_MAIN_LINE_EDITOR_HPP

#include <cstddef>

class LineEditor {
public:
    static constexpr std::size_t kMaxBytes = 128;
    static constexpr char kTooLongMessage[] = "Input line exceeds 128 UTF-8 bytes";

    enum class Event {
        None,
        Echo,
        Erase,
        Line,
        LineTooLong,
    };

    Event feed(unsigned char byte);
    const char* line() const { return buffer_; }
    std::size_t length() const { return length_; }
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
