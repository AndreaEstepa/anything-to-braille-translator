#include "pipeline/TextToBraillePipeline.hpp"

namespace a2b {

TextToBraillePipeline::TextToBraillePipeline(const Encoding& encoding, const Translator& translator): encoding_(encoding), translator_(translator) {}

PipelineResult TextToBraillePipeline::convert(
    const std::uint8_t* input,
    std::size_t inputLength,
    char32_t* codePoints,
    std::size_t codePointCapacity,
    BrailleCell* cells,
    std::size_t cellCapacity,
    std::size_t* cellSources) const {
    PipelineResult result{PipelineStage::Decode, std::nullopt, std::nullopt};

    const DecodeResult decode = encoding_.decode(input, inputLength, codePoints, codePointCapacity);
    result.decodeResult = decode;
    if (decode.status != DecodeStatus::Success)
        return result;

    result.stage = PipelineStage::Translate;
    const TranslationResult translation = translator_.translate(codePoints, decode.codePointsWritten, cells, cellCapacity, cellSources);
    result.translationResult = translation;
    if (translation.status != TranslationStatus::Success)
        return result;

    result.stage = PipelineStage::Complete;
    return result;
}
}
