#ifndef A2B_TRANSLATION_BASIC_BRAILLE_TRANSLATOR_HPP
#define A2B_TRANSLATION_BASIC_BRAILLE_TRANSLATOR_HPP

#include "translation/Translator.hpp"

namespace a2b {

class BasicBrailleTranslator final : public Translator {
public:
    // skipUnsupported = false: an unsupported character stops the translation
    // with UnsupportedCharacter. true: it is ignored (counted in
    // skippedCharacters) and the rest of the text is translated; useful for
    // OCR text, which may contain symbols such as '¿' or '€'.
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