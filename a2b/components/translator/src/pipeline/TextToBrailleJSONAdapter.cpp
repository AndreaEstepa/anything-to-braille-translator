#include "a2b/pipeline/TextToBrailleJSONAdapter.hpp"

#include "a2b/pipeline/TextToBraillePipeline.hpp"

namespace a2b {

TextToBrailleJSONAdapter::TextToBrailleJSONAdapter(
    const Encoding& encoding,
    const Translator& translator,
    const JSONSerializer& serializer)
    : encoding_(encoding),
      translator_(translator),
      serializer_(serializer) {}

TextToBrailleJSONResult TextToBrailleJSONAdapter::convert(
    const std::uint8_t* input,
    std::size_t inputLength,
    char* jsonOutput,
    std::size_t jsonCapacity) const {
    TextToBrailleJSONResult result = {
        TextToBrailleJSONStage::InputTooLong,
        std::nullopt,
        std::nullopt,
        std::nullopt
    };

    if (inputLength > kMaxInputBytes) {
        return result;
    }

    char32_t codePoints[kMaxInputBytes] = {};
    BrailleCell cells[kMaxCells] = {};

    const TextToBraillePipeline pipeline(encoding_, translator_);
    const PipelineResult pipelineResult = pipeline.convert(
        input,
        inputLength,
        codePoints,
        kMaxInputBytes,
        cells,
        kMaxCells);

    if (!pipelineResult.succeeded()) {
        if (pipelineResult.stage == PipelineStage::Decode) {
            result.stage = TextToBrailleJSONStage::Decode;
            result.decodeResult = pipelineResult.decodeResult;
            return result;
        }

        result.stage = TextToBrailleJSONStage::Translate;
        result.translationResult = pipelineResult.translationResult;
        return result;
    }

    const TranslationResult& translationResult =
        pipelineResult.translationResult.value();
    result.translationResult = translationResult;

    const SerializeResult serializeResult = serializer_.serialize(
        cells,
        translationResult.cellsWritten,
        jsonOutput,
        jsonCapacity);

    result.serializeResult = serializeResult;

    if (serializeResult.status != SerializeStatus::Success) {
        result.stage = TextToBrailleJSONStage::Serialize;
        return result;
    }

    result.stage = TextToBrailleJSONStage::Complete;
    return result;
}
}
