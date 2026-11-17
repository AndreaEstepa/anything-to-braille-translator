#include "BraillePresenter.hpp"

#include <cstdio>
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

namespace {
constexpr char kLogTag[] = "presenter";
constexpr char kRaised[] = "●";  // ●
constexpr char kFlat[] = "○";    // ○
constexpr char32_t kBrailleBlock = 0x2800;

// Writes codePoint as UTF-8 into output (at least 5 bytes).
void encodeUtf8(char32_t codePoint, char* output) {
    std::size_t n = 0;
    if (codePoint < 0x80) {
        output[n++] = static_cast<char>(codePoint);
    } else if (codePoint < 0x800) {
        output[n++] = static_cast<char>(0xC0 | (codePoint >> 6));
        output[n++] = static_cast<char>(0x80 | (codePoint & 0x3F));
    } else if (codePoint < 0x10000) {
        output[n++] = static_cast<char>(0xE0 | (codePoint >> 12));
        output[n++] = static_cast<char>(0x80 | ((codePoint >> 6) & 0x3F));
        output[n++] = static_cast<char>(0x80 | (codePoint & 0x3F));
    } else {
        output[n++] = static_cast<char>(0xF0 | (codePoint >> 18));
        output[n++] = static_cast<char>(0x80 | ((codePoint >> 12) & 0x3F));
        output[n++] = static_cast<char>(0x80 | ((codePoint >> 6) & 0x3F));
        output[n++] = static_cast<char>(0x80 | (codePoint & 0x3F));
    }
    output[n] = '\0';
}

void printCell(
    std::size_t position,
    std::size_t cellCount,
    char32_t source,
    std::size_t part,
    std::size_t parts,
    const a2b::BrailleCell& cell) {
    char sourceText[5];
    char glyph[5];
    encodeUtf8(source, sourceText);
    encodeUtf8(kBrailleBlock + cell.pattern(), glyph);

    std::printf("\n[%u/%u] '%s'", static_cast<unsigned>(position), static_cast<unsigned>(cellCount), sourceText);
    if (parts > 1)
        std::printf(" (celda %u de %u)", static_cast<unsigned>(part), static_cast<unsigned>(parts));
    std::printf("  %s  puntos:", glyph);

    bool anyRaised = false;
    for (std::uint8_t dot = 1; dot <= 6; ++dot) {
        if (cell.dotIsRaised(dot)) {
            std::printf(" %u", static_cast<unsigned>(dot));
            anyRaised = true;
        }
    }
    if (!anyRaised)
        std::printf(" ninguno");
    std::printf("\n");

    // Rows: dots 1|4, 2|5, 3|6.
    for (std::uint8_t row = 1; row <= 3; ++row) {
        std::printf("    %s %s\n",
            cell.dotIsRaised(row) ? kRaised : kFlat,
            cell.dotIsRaised(row + 3) ? kRaised : kFlat);
    }
    std::fflush(stdout);
}
}

BraillePresenter::BraillePresenter(a2b::DisplayActuator& display, std::uint32_t cellIntervalMs)
    : display_(display), cellIntervalMs_(cellIntervalMs) {}

void BraillePresenter::present(
    const char32_t* codePoints,
    const a2b::BrailleCell* cells,
    const std::size_t* cellSources,
    std::size_t cellCount) {
    std::size_t groupStart = 0;
    for (std::size_t index = 0; index < cellCount; ++index) {
        const std::size_t source = cellSources[index];
        if (index == 0 || source != cellSources[index - 1])
            groupStart = index;
        std::size_t groupEnd = index + 1;
        while (groupEnd < cellCount && cellSources[groupEnd] == source)
            ++groupEnd;

        printCell(index + 1, cellCount, codePoints[source], index - groupStart + 1, groupEnd - groupStart, cells[index]);
        render(cells[index]);
        vTaskDelay(pdMS_TO_TICKS(cellIntervalMs_));
    }
    render(a2b::BrailleCell());
    std::printf("\nFin de la frase.\n");
}

void BraillePresenter::render(const a2b::BrailleCell& cell) {
    const a2b::DisplayStatus status = display_.render(&cell, 1);
    if (status != a2b::DisplayStatus::Success)
        ESP_LOGW(kLogTag, "Display render failed (status=%u)", static_cast<unsigned>(status));
}
