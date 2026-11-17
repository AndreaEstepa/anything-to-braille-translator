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

} // namespace

TranslationResult BasicBrailleTranslator::translate(
    const char32_t* input,
    std::size_t inputLength,
    BrailleCell* output,
    std::size_t outputCapacity,
    std::size_t* sourceIndices) const {
    if ((inputLength != 0 && input == nullptr) || (outputCapacity != 0 && output == nullptr))
        return {TranslationStatus::InvalidArgument, 0, 0, 0};

    std::size_t outputOffset = 0;
    bool inNumber = false;

    for (std::size_t inputOffset = 0; inputOffset < inputLength; ++inputOffset) {
        const char32_t codePoint = input[inputOffset];
        std::uint8_t cells[2] = {0, 0};
        std::size_t cellCount = 0;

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
        } else if (codePoint >= U'\u2800' && codePoint <= U'\u28FF') {
            inNumber = false;
            cells[0] = static_cast<std::uint8_t>(codePoint - U'\u2800');
            cellCount = 1;
        } else if (findPunctuationPattern(codePoint, cells[0])) {
            inNumber = false;
            cellCount = 1;
        } else {
            return {TranslationStatus::UnsupportedCharacter, inputOffset, outputOffset, inputOffset};
        }

        if (outputCapacity - outputOffset < cellCount)
            return {TranslationStatus::OutputTooSmall, inputOffset, outputOffset, inputOffset};

        for (std::size_t i = 0; i < cellCount; ++i) {
            if (sourceIndices != nullptr)
                sourceIndices[outputOffset] = inputOffset;
            output[outputOffset++] = BrailleCell(cells[i]);
        }
    }

    return {TranslationStatus::Success, inputLength, outputOffset, inputLength};
}

} // namespace a2b