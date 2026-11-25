#ifndef A2B_TRANSLATION_TRANSLATOR_HPP
#define A2B_TRANSLATION_TRANSLATOR_HPP

#include <cstddef>
#include <cstdint>
#include "core/BrailleCell.hpp"

namespace a2b {
enum class TranslationStatus : std::uint8_t {Success, InvalidArgument, UnsupportedCharacter,OutputTooSmall};

struct TranslationResult {
    TranslationStatus status;
    std::size_t codePointsConsumed;
    std::size_t cellsWritten;
    std::size_t errorOffset;
    // Characters ignored because they are not supported (only when the
    // translator is configured to skip them instead of failing).
    std::size_t skippedCharacters;
};

class Translator {
public:
    virtual ~Translator() = default;
    // sourceIndices is optional (may be nullptr). When provided it must have
    // outputCapacity elements; sourceIndices[i] receives the index in input of
    // the code point that produced output[i] (e.g. a capital indicator and its
    // letter share the same index).
    virtual TranslationResult translate(
        const char32_t* input,
        std::size_t inputLength,
        BrailleCell* output,
        std::size_t outputCapacity,
        std::size_t* sourceIndices) const = 0;
};
}
#endif