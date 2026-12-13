#include "LineEditor.hpp"

namespace {
constexpr unsigned char kBackspace = 0x08;
constexpr unsigned char kDelete = 0x7F;
constexpr unsigned char kEscape = 0x1B;

bool isUtf8Continuation(char byte) {
    return (static_cast<unsigned char>(byte) & 0xC0) == 0x80;
}
}

LineEditor::Event LineEditor::feed(unsigned char byte) {
    if (complete_) {
        // The previous line has been read: start a new one.
        complete_ = false;
        length_ = 0;
        overflow_ = false;
        buffer_[0] = '\0';
    }
    if (consumeEscape(byte))
        return Event::None;

    // CR, LF or CRLF: the LF of a CRLF is not a second (empty) line.
    if (byte == '\n' && lastWasCarriageReturn_) {
        lastWasCarriageReturn_ = false;
        return Event::None;
    }
    lastWasCarriageReturn_ = byte == '\r';

    if (byte == '\r' || byte == '\n') {
        buffer_[length_] = '\0';
        complete_ = true;
        return overflow_ ? Event::LineTooLong : Event::Line;
    }
    if (byte == kBackspace || byte == kDelete) {
        if (length_ == 0 || overflow_)
            return Event::None;
        do {
            --length_;
        } while (length_ > 0 && isUtf8Continuation(buffer_[length_]));
        buffer_[length_] = '\0';
        return Event::Erase;
    }
    if (byte < 0x20)
        return Event::None;
    if (overflow_ || length_ >= kMaxBytes) {
        overflow_ = true;
        return Event::None;
    }
    buffer_[length_++] = static_cast<char>(byte);
    return Event::Echo;
}

void LineEditor::reset() {
    length_ = 0;
    overflow_ = false;
    complete_ = false;
    lastWasCarriageReturn_ = false;
    escape_ = Escape::None;
    buffer_[0] = '\0';
}

// ESC [ ... final  (CSI, e.g. arrows "ESC [ A", Supr "ESC [ 3 ~")
// ESC O final      (SS3, e.g. F1 or arrows in some terminals)
// ESC x            (any other two-byte sequence)
bool LineEditor::consumeEscape(unsigned char byte) {
    switch (escape_) {
    case Escape::None:
        if (byte != kEscape)
            return false;
        escape_ = Escape::Started;
        return true;
    case Escape::Started:
        escape_ = (byte == '[' || byte == 'O') ? Escape::Sequence : Escape::None;
        return true;
    case Escape::Sequence:
        if (byte >= 0x40 && byte <= 0x7E)
            escape_ = Escape::None;
        return true;
    }
    return false;
}
