#include "CellView.hpp"

#include "esp_log.h"

CellView::CellView(a2b::DisplayActuator& display, const char* name) : display_(display), name_(name) {}

void CellView::show(const a2b::CharacterStep& step) {
    if (step.cellCount > 0)
        render(step.cells[step.cellCount - 1]);
}

void CellView::clear() {
    render(a2b::BrailleCell());
}

void CellView::render(const a2b::BrailleCell& cell) {
    const a2b::DisplayStatus status = display_.render(&cell, 1);
    if (status != a2b::DisplayStatus::Success)
        ESP_LOGW(name_, "Render failed (status=%u)", static_cast<unsigned>(status));
}
