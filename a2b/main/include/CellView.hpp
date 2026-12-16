#ifndef A2B_MAIN_CELL_VIEW_HPP
#define A2B_MAIN_CELL_VIEW_HPP

#include "hardware/CharacterView.hpp"
#include "hardware/DisplayActuator.hpp"

class CellView final : public a2b::CharacterView {
public:
    CellView(a2b::DisplayActuator& display, const char* name);

    void show(const a2b::CharacterStep& step) override;
    void clear() override;
    void sleep() override { display_.sleep(); }

private:
    void render(const a2b::BrailleCell& cell);

    a2b::DisplayActuator& display_;
    const char* name_;
};
#endif
