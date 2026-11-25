#include "ConsoleView.hpp"
#include "ConsoleOutput.hpp"

#include <cstdint>
#include <cstdio>

namespace {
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
}

// Prints one source character with all the cells it produces side by side,
// e.g. "[1/3] 'H'  ⠠⠓  puntos: 6 | 1 2 5" followed by the dot matrix.
void ConsoleView::show(const a2b::CharacterStep& step) {
    const a2b::BrailleCell* cells = step.cells;
    const std::size_t cellCount = step.cellCount;
    char sourceText[5];
    encodeUtf8(step.source, sourceText);
    consolePrintf("\n[%u/%u] '%s'  ", static_cast<unsigned>(step.position), static_cast<unsigned>(step.total), sourceText);

    for (std::size_t i = 0; i < cellCount; ++i) {
        char glyph[5];
        encodeUtf8(kBrailleBlock + cells[i].pattern(), glyph);
        consolePrintf("%s", glyph);
    }
    consolePrintf("  puntos:");

    for (std::size_t i = 0; i < cellCount; ++i) {
        if (i > 0)
            consolePrintf(" |");
        bool anyRaised = false;
        for (std::uint8_t dot = 1; dot <= 6; ++dot) {
            if (cells[i].dotIsRaised(dot)) {
                consolePrintf(" %u", static_cast<unsigned>(dot));
                anyRaised = true;
            }
        }
        if (!anyRaised)
            consolePrintf(" ninguno");
    }
    consolePrintf("\n");

    // Rows: dots 1|4, 2|5, 3|6; cells separated by three spaces.
    for (std::uint8_t row = 1; row <= 3; ++row) {
        consolePrintf("   ");
        for (std::size_t i = 0; i < cellCount; ++i) {
            consolePrintf(" %s %s ",
                cells[i].dotIsRaised(row) ? kRaised : kFlat,
                cells[i].dotIsRaised(row + 3) ? kRaised : kFlat);
            if (i + 1 < cellCount)
                consolePrintf(" ");
        }
        consolePrintf("\n");
    }
    std::fflush(stdout);
}

void ConsoleView::clear() {
    consolePrintf("\nFin de la frase.\n");
    std::fflush(stdout);
}
