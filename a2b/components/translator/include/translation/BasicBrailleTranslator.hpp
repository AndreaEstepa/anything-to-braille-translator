#ifndef A2B_TRANSLATION_BASIC_BRAILLE_TRANSLATOR_HPP
#define A2B_TRANSLATION_BASIC_BRAILLE_TRANSLATOR_HPP

#include "translation/Translator.hpp"

namespace a2b {

class BasicBrailleTranslator final : public Translator {
public:
    explicit BasicBrailleTranslator(bool skipUnsupported = false) : skipUnsupported_(skipUnsupported) {}

    TranslationResult translate(
        const char32_t* input,
        std::size_t inputLength,
        BrailleCell* output,
        std::size_t outputCapacity,
        std::size_t* sourceIndices) const override;

private:
    bool skipUnsupported_;
};
}
#endif