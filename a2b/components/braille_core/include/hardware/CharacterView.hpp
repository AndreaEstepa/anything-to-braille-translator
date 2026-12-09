#ifndef A2B_HARDWARE_CHARACTER_VIEW_HPP
#define A2B_HARDWARE_CHARACTER_VIEW_HPP

#include <cstddef>
#include "core/BrailleCell.hpp"

namespace a2b {

// One source character and the Braille cells it produces (two for capitals
// and for the first digit of a number).
struct CharacterStep {
    char32_t source;
    const BrailleCell* cells;
    std::size_t cellCount;
    std::size_t position; // 1-based, counted in characters
    std::size_t total;
};

// Any output that shows a text one character at a time (console, OLED,
// LEDs...).
class CharacterView {
public:
    virtual ~CharacterView() = default;
    virtual void show(const CharacterStep& step) = 0;
    // Called once the whole text has been shown.
    virtual void clear() = 0;
    // Power saving: turns the output off until the next show() or clear().
    virtual void sleep() {}
};
}
#endif
