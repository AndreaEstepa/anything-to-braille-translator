#ifndef A2B_MAIN_CONSOLE_VIEW_HPP
#define A2B_MAIN_CONSOLE_VIEW_HPP

#include "hardware/CharacterView.hpp"

class ConsoleView final : public a2b::CharacterView {
public:
    void show(const a2b::CharacterStep& step) override;
    void clear() override;
};
#endif
