#include "translation/BasicBrailleTranslator.hpp"
#include "translation/BasicBraillePatterns.hpp"

namespace a2b {
namespace {

bool findPunctuationPattern(char32_t codePoint, std::uint8_t& pattern) {
    for (const auto& entry : detail::kPunctuationPatterns) {
        if (entry.codePoint == codePoint) {
            pattern = entry.pattern;
            return true;
        }
    }
    return false;
}

bool findSpanishLetterPattern(char32_t codePoint, std::uint8_t& pattern, bool& uppercase) {
    for (const auto& entry : detail::kSpanishLetterPatterns) {
        if (codePoint == entry.lowercase || codePoint == entry.uppercase) {
            pattern = entry.pattern;
            uppercase = (codePoint == entry.uppercase);
            return true;
        }
    }
    return false;
}

} // namespace

TranslationResult BasicBrailleTranslator::translate(
    const char32_t* input,
    std::size_t inputLength,
    BrailleCell* output,
    std::size_t outputCapacity,
    std::size_t* sourceIndices) const {
    if ((inputLength != 0 && input == nullptr) || (outputCapacity != 0 && output == nullptr))
        return {TranslationStatus::InvalidArgument, 0, 0, 0, 0};

    std::size_t outputOffset = 0;
    bool inNumber = false;
    std::size_t skipped = 0;

    for (std::size_t inputOffset = 0; inputOffset < inputLength; ++inputOffset) {
        const char32_t codePoint = input[inputOffset];
        std::uint8_t cells[2] = {0, 0};
        std::size_t cellCount = 0;
        std::uint8_t spanishPattern = 0;
        bool spanishUppercase = false;

        if (codePoint >= U'a' && codePoint <= U'z') {
            inNumber = false;
            cells[0] = detail::kLetterPatterns[codePoint - U'a'];
            cellCount = 1;
        } else if (codePoint >= U'A' && codePoint <= U'Z') {
            inNumber = false;
            cells[0] = detail::kCapitalIndicator;
            cells[1] = detail::kLetterPatterns[codePoint - U'A'];
            cellCount = 2;
        } else if (codePoint >= U'0' && codePoint <= U'9') {
            const std::uint8_t digitPattern = detail::kDigitPatterns[codePoint - U'0'];
            if (!inNumber) {
                cells[0] = detail::kNumberIndicator;
                cells[1] = digitPattern;
                cellCount = 2;
                inNumber = true;
            } else {
                cells[0] = digitPattern;
                cellCount = 1;
            }
        } else if (codePoint == U'\n' && inputOffset > 0 && input[inputOffset - 1] == U'\r') {
            // CRLF counts as a single line break (the CR already produced it).
            inNumber = false;
            continue;
        } else if (codePoint == U'\r' || codePoint == U'\n') {
            // Line break (e.g. between OCR lines): shown as an empty cell.
            inNumber = false;
            cells[0] = 0;
            cellCount = 1;
        } else if (findSpanishLetterPattern(codePoint, spanishPattern, spanishUppercase)) {
            inNumber = false;
            if (spanishUppercase) {
                cells[0] = detail::kCapitalIndicator;
                cells[1] = spanishPattern;
                cellCount = 2;
            } else {
                cells[0] = spanishPattern;
                cellCount = 1;
            }
        } else if (codePoint >= U'\u2800' && codePoint <= U'\u28FF') {
            inNumber = false;
            cells[0] = static_cast<std::uint8_t>(codePoint - U'\u2800');
            cellCount = 1;
        } else if (findPunctuationPattern(codePoint, cells[0])) {
            inNumber = false;
            cellCount = 1;
        } else if (skipUnsupported_) {
            inNumber = false;
            ++skipped;
            continue;
        } else {
            return {TranslationStatus::UnsupportedCharacter, inputOffset, outputOffset, inputOffset, skipped};
        }

        if (outputCapacity - outputOffset < cellCount)
            return {TranslationStatus::OutputTooSmall, inputOffset, outputOffset, inputOffset, skipped};

        for (std::size_t i = 0; i < cellCount; ++i) {
            if (sourceIndices != nullptr)
                sourceIndices[outputOffset] = inputOffset;
            output[outputOffset++] = BrailleCell(cells[i]);
        }
    }

    return {TranslationStatus::Success, inputLength, outputOffset, inputLength, skipped};
}

} // namespace a2b