#include "LedView.hpp"

#include "esp_log.h"

namespace {
constexpr char kLogTag[] = "leds";
}

LedView::LedView(a2b::DisplayActuator& display) : display_(display) {}

void LedView::show(const a2b::CharacterStep& step) {
    if (step.cellCount > 0)
        render(step.cells[step.cellCount - 1]);
}

void LedView::clear() {
    render(a2b::BrailleCell());
}

void LedView::render(const a2b::BrailleCell& cell) {
    const a2b::DisplayStatus status = display_.render(&cell, 1);
    if (status != a2b::DisplayStatus::Success)
        ESP_LOGW(kLogTag, "LED render failed (status=%u)", static_cast<unsigned>(status));
}
