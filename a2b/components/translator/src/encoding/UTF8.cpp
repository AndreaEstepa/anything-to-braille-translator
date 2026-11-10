#include "a2b/encoding/UTF8.hpp"

namespace a2b {

DecodeResult UTF8::decode(
    const std::uint8_t* input,
    std::size_t inputLength,
    char32_t* output,
    std::size_t outputCapacity) const {
    if ((inputLength != 0 && input == nullptr) ||(outputCapacity != 0 && output == nullptr))
        return {DecodeStatus::InvalidArgument, 0, 0, 0};
    std::size_t inputOffset = 0;
    std::size_t outputOffset = 0;
    while (inputOffset < inputLength) {
        const std::size_t sequenceOffset = inputOffset;
        const std::uint8_t lead = input[inputOffset];
        std::size_t sequenceLength = 0;
        char32_t codePoint = 0;
        char32_t minimumCodePoint = 0;

        if(lead <= 0x7F) {
            sequenceLength = 1;
            codePoint = lead;
        }else if (lead >= 0xC2 && lead <= 0xDF) {
            sequenceLength = 2;
            codePoint = lead & 0x1F;
            minimumCodePoint = 0x80;
        }else if(lead >= 0xE0 && lead <= 0xEF) {
            sequenceLength = 3;
            codePoint = lead & 0x0F;
            minimumCodePoint = 0x800;
        }else if(lead >= 0xF0 && lead <= 0xF4) {
            sequenceLength = 4;
            codePoint = lead & 0x07;
            minimumCodePoint = 0x10000;
        }else
            return {DecodeStatus::InvalidUtf8, sequenceOffset, outputOffset, sequenceOffset};
        if (inputLength - sequenceOffset < sequenceLength)
            return {DecodeStatus::InvalidUtf8, sequenceOffset, outputOffset, sequenceOffset};
        for (std::size_t index = 1; index < sequenceLength; ++index) {
            const std::uint8_t continuation = input[sequenceOffset + index];
            if ((continuation & 0xC0) != 0x80)
                return {DecodeStatus::InvalidUtf8,sequenceOffset,outputOffset,sequenceOffset + index};
            codePoint = (codePoint << 6) | (continuation & 0x3F);
        }
        if (codePoint < minimumCodePoint ||(codePoint >= 0xD800 && codePoint <= 0xDFFF) ||codePoint > 0x10FFFF)
            return {DecodeStatus::InvalidUtf8, sequenceOffset, outputOffset, sequenceOffset};
        if (outputOffset == outputCapacity)
            return {DecodeStatus::OutputTooSmall, sequenceOffset, outputOffset, sequenceOffset};
        output[outputOffset++] = codePoint;
        inputOffset += sequenceLength;
    }
    return {DecodeStatus::Success, inputLength, outputOffset, inputLength};
}
}