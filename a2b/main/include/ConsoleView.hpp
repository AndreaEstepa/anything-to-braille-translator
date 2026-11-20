#ifndef A2B_MAIN_CONSOLE_VIEW_HPP
#define A2B_MAIN_CONSOLE_VIEW_HPP

#include "hardware/CharacterView.hpp"

// Prints each character with its cells on stdout, e.g.
// "[1/3] 'H'  ⠠⠓  puntos: 6 | 1 2 5" followed by the 2x3 dot matrices.
class ConsoleView final : public a2b::CharacterView {
public:
    void show(const a2b::CharacterStep& step) override;
    void clear() override;
};
#endif
