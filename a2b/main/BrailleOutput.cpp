#include "BrailleOutput.hpp"

#include <cstdint>
#include "esp_log.h"

namespace {
constexpr char kLogTag[] = "a2b";

void logPipelineError(const a2b::PipelineResult& result) {
    switch (result.stage) {
    case a2b::PipelineStage::Decode:
        ESP_LOGE(kLogTag, "UTF-8 decoding failed (status=%u, offset=%u)", static_cast<unsigned>(result.decodeResult->status), static_cast<unsigned>(result.decodeResult->errorOffset));
        break;
    case a2b::PipelineStage::Translate:
        ESP_LOGE(kLogTag, "Braille translation failed (status=%u, offset=%u)", static_cast<unsigned>(result.translationResult->status), static_cast<unsigned>(result.translationResult->errorOffset));
        break;
    case a2b::PipelineStage::Complete:
        break;
    }
}
}

BrailleOutput::BrailleOutput(const a2b::TextToBraillePipeline& pipeline, const a2b::Serializer& serializer, BraillePresenter& presenter)
    : pipeline_(pipeline), serializer_(serializer), presenter_(presenter) {}

void BrailleOutput::show(const char* text, std::size_t length) {
    const a2b::PipelineResult result = pipeline_.convert(reinterpret_cast<const std::uint8_t*>(text), length,
                                                         codePoints_, kMaxTextBytes, cells_, kCellCapacity, cellSources_);
    if (!result.succeeded()) {
        logPipelineError(result);
        return;
    }
    const std::size_t cellCount = result.translationResult->cellsWritten;
    if (result.translationResult->skippedCharacters > 0)
        ESP_LOGW(kLogTag, "%u caracteres no soportados se han omitido", static_cast<unsigned>(result.translationResult->skippedCharacters));

    const a2b::SerializeResult serialized = serializer_.serialize(cells_, cellCount, json_, sizeof(json_));
    if (serialized.status == a2b::SerializeStatus::Success)
        ESP_LOGI(kLogTag, "Braille JSON: %s", json_);
    else
        ESP_LOGE(kLogTag, "JSON serialization failed (status=%u, required=%u)", static_cast<unsigned>(serialized.status), static_cast<unsigned>(serialized.requiredCapacity));

    presenter_.present(codePoints_, cells_, cellSources_, cellCount);
}
