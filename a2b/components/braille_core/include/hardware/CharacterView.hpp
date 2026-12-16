#ifndef A2B_HARDWARE_CHARACTER_VIEW_HPP
#define A2B_HARDWARE_CHARACTER_VIEW_HPP

#include <cstddef>
#include "core/BrailleCell.hpp"

namespace a2b {
struct CharacterStep {
    char32_t source;
    const BrailleCell* cells;
    std::size_t cellCount;
    std::size_t position;
    std::size_t total;
};

class CharacterView {
public:
    virtual ~CharacterView() = default;
    virtual void show(const CharacterStep& step) = 0;
    virtual void clear() = 0;
    virtual void sleep() {}
};
}
#endif
