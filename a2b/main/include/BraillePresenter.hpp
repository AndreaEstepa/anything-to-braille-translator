#ifndef A2B_MAIN_BRAILLE_PRESENTER_HPP
#define A2B_MAIN_BRAILLE_PRESENTER_HPP

#include <cstddef>
#include <cstdint>
#include "core/BrailleCell.hpp"
#include "hardware/CharacterView.hpp"

// Shows translated text one character at a time on every view (console,
// OLED, LEDs...), holding each step for a fixed interval. Characters that
// need two cells (capitals, first digit of a number) are a single step.
// Blocks until the whole text is shown.
class BraillePresenter {
public:
    // views must outlive the presenter.
    BraillePresenter(a2b::CharacterView* const* views, std::size_t viewCount, std::uint32_t cellIntervalMs);

    void present(
        const char32_t* codePoints,
        const a2b::BrailleCell* cells,
        const std::size_t* cellSources,
        std::size_t cellCount);

private:
    a2b::CharacterView* const* views_;
    std::size_t viewCount_;
    std::uint32_t cellIntervalMs_;
};
#endif
