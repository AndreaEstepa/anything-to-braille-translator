#ifndef A2B_PIPELINE_TEXT_TO_BRAILLE_PIPELINE_HPP
#define A2B_PIPELINE_TEXT_TO_BRAILLE_PIPELINE_HPP

#include <cstddef>
#include <cstdint>
#include <optional>
#include "a2b/encoding/Encoding.hpp"
#include "a2b/translation/Translator.hpp"

namespace a2b {
enum class PipelineStage : std::uint8_t {Complete, Decode, Translate};

struct PipelineResult {
    PipelineStage stage;
    std::optional<DecodeResult> decodeResult;
    std::optional<TranslationResult> translationResult;

    bool succeeded() const { return stage == PipelineStage::Complete; }
};

class TextToBraillePipeline final {
public:
    TextToBraillePipeline(
        const Encoding& encoding,
        const Translator& translator);

    PipelineResult convert(
        const std::uint8_t* input,
        std::size_t inputLength,
        char32_t* codePoints,
        std::size_t codePointCapacity,
        BrailleCell* cells,
        std::size_t cellCapacity) const;

private:
    const Encoding& encoding_;
    const Translator& translator_;
};
}
#endif
