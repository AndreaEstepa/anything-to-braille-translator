#ifndef A2B_TRANSLATION_BASIC_BRAILLE_TRANSLATOR_HPP
#define A2B_TRANSLATION_BASIC_BRAILLE_TRANSLATOR_HPP

#include "a2b/translation/Translator.hpp"

namespace a2b {

class BasicBrailleTranslator final : public Translator {
public:
    TranslationResult translate(
        const char32_t* input,
        std::size_t inputLength,
        BrailleCell* output,
        std::size_t outputCapacity) const override;
};
}
#endif