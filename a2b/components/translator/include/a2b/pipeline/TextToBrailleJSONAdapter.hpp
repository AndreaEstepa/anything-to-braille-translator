#ifndef A2B_PIPELINE_TEXT_TO_BRAILLE_JSON_ADAPTER_HPP
#define A2B_PIPELINE_TEXT_TO_BRAILLE_JSON_ADAPTER_HPP

#include <cstddef>
#include <cstdint>
#include <optional>
#include "a2b/encoding/Encoding.hpp"
#include "a2b/serialization/JSONSerializer.hpp"
#include "a2b/translation/Translator.hpp"

namespace a2b {

enum class TextToBrailleJSONStage : std::uint8_t {
    InputTooLong,
    Decode,
    Translate,
    Serialize,
    Complete
};

struct TextToBrailleJSONResult {
    TextToBrailleJSONStage stage;
    std::optional<DecodeResult> decodeResult;
    std::optional<TranslationResult> translationResult;
    std::optional<SerializeResult> serializeResult;

    bool succeeded() const {
        return stage == TextToBrailleJSONStage::Complete;
    }
};

class TextToBrailleJSONAdapter final {
public:
    // El adaptador usa buffers de trabajo de tamaño fijo para el ESP32.
    static constexpr std::size_t kMaxInputBytes = 128;
    static constexpr std::size_t kMaxCells = kMaxInputBytes * 2;
    static constexpr std::size_t kMaxJsonBytes = kMaxCells * 4 + 2;

    TextToBrailleJSONAdapter(
        const Encoding& encoding,
        const Translator& translator,
        const JSONSerializer& serializer);

    TextToBrailleJSONResult convert(
        const std::uint8_t* input,
        std::size_t inputLength,
        char* jsonOutput,
        std::size_t jsonCapacity) const;

private:
    const Encoding& encoding_;
    const Translator& translator_;
    const JSONSerializer& serializer_;
};
}
#endif