#ifndef A2B_MAIN_BRAILLE_PRESENTER_HPP
#define A2B_MAIN_BRAILLE_PRESENTER_HPP

#include <cstddef>
#include <cstdint>
#include "core/BrailleCell.hpp"
#include "hardware/DisplayActuator.hpp"

// Shows translated cells one at a time: prints each cell (source character,
// Unicode Braille glyph and 2x3 dot matrix) and renders it on the display,
// holding it for a fixed interval. Blocks until the whole text is shown.
class BraillePresenter {
public:
    BraillePresenter(a2b::DisplayActuator& display, std::uint32_t cellIntervalMs);

    void present(
        const char32_t* codePoints,
        const a2b::BrailleCell* cells,
        const std::size_t* cellSources,
        std::size_t cellCount);

private:
    void render(const a2b::BrailleCell& cell);

    a2b::DisplayActuator& display_;
    std::uint32_t cellIntervalMs_;
};
#endif
