#include <cstddef>
#include <cstdint>
#include "esp_log.h"
#include "a2b/translation/BasicBrailleTranslator.hpp"
#include "a2b/serialization/JSONSerializer.hpp"
#include "a2b/encoding/UTF8.hpp"

namespace {
constexpr char kLogTag[] = "a2b";
constexpr std::uint8_t kInput[] = "hola";
constexpr std::size_t kInputLength = sizeof(kInput) - 1;
constexpr std::size_t kBufferCapacity = 128;
constexpr std::size_t kJsonCapacity = kBufferCapacity * 4 + 2;
}

extern "C" void app_main(void) {
    a2b::UTF8 decoder;
    a2b::BasicBrailleTranslator translator;
    a2b::JSONSerializer serializer;
    char32_t codePoints[kBufferCapacity];
    a2b::BrailleCell cells[kBufferCapacity];
    char jsonOutput[kJsonCapacity];

    const a2b::DecodeResult decodeResult = decoder.decode(kInput, kInputLength, codePoints, kBufferCapacity);
    if (decodeResult.status != a2b::DecodeStatus::Success) {
        ESP_LOGE(kLogTag,"UTF-8 decoding failed (status=%u, offset=%u)", static_cast<unsigned>(decodeResult.status), static_cast<unsigned>(decodeResult.errorOffset));
        return;
    }
    const a2b::TranslationResult translationResult = translator.translate(codePoints, decodeResult.codePointsWritten, cells, kBufferCapacity);
    if (translationResult.status != a2b::TranslationStatus::Success) {
        ESP_LOGE(kLogTag,"Braille translation failed (status=%u, offset=%u)", static_cast<unsigned>(translationResult.status), static_cast<unsigned>(translationResult.errorOffset));
        return;
    }
    const a2b::SerializeResult serializeResult = serializer.serialize(cells, translationResult.cellsWritten, jsonOutput, sizeof(jsonOutput));
    if (serializeResult.status != a2b::SerializeStatus::Success) {
        ESP_LOGE(kLogTag, "JSON serialization failed (status=%u, required=%u)", static_cast<unsigned>(serializeResult.status), static_cast<unsigned>(serializeResult.requiredCapacity));
        return;
    }
    ESP_LOGI(kLogTag, "Braille JSON: %s", jsonOutput);
}