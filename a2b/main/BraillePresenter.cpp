#include "BraillePresenter.hpp"

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

namespace {
// Number of cells, starting at start, that come from the same character.
std::size_t groupLength(const std::size_t* cellSources, std::size_t start, std::size_t cellCount) {
    std::size_t end = start + 1;
    while (end < cellCount && cellSources[end] == cellSources[start])
        ++end;
    return end - start;
}
}

BraillePresenter::BraillePresenter(a2b::CharacterView* const* views, std::size_t viewCount, std::uint32_t cellIntervalMs)
    : views_(views), viewCount_(viewCount), cellIntervalMs_(cellIntervalMs) {}

void BraillePresenter::present(
    const char32_t* codePoints,
    const a2b::BrailleCell* cells,
    const std::size_t* cellSources,
    std::size_t cellCount) {
    std::size_t total = 0;
    for (std::size_t index = 0; index < cellCount; index += groupLength(cellSources, index, cellCount))
        ++total;

    // One step per character: a capital letter or the first digit of a number
    // (indicator + letter) is shown once, with both cells together.
    std::size_t position = 0;
    for (std::size_t index = 0; index < cellCount;) {
        const std::size_t length = groupLength(cellSources, index, cellCount);
        const a2b::CharacterStep step{codePoints[cellSources[index]], &cells[index], length, ++position, total};
        for (std::size_t view = 0; view < viewCount_; ++view)
            views_[view]->show(step);
        vTaskDelay(pdMS_TO_TICKS(cellIntervalMs_));
        index += length;
    }
    for (std::size_t view = 0; view < viewCount_; ++view)
        views_[view]->clear();
}
