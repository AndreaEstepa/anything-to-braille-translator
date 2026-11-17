#ifndef A2B_ENCODING_ENCODING_HPP
#define A2B_ENCODING_ENCODING_HPP

#include <cstddef>
#include <cstdint>

namespace a2b {
enum class DecodeStatus : std::uint8_t {Success,InvalidArgument, InvalidUtf8, OutputTooSmall};
struct DecodeResult {
    DecodeStatus status;
    std::size_t bytesConsumed;
    std::size_t codePointsWritten;
    std::size_t errorOffset;
};

class Encoding {
public:
    virtual ~Encoding() = default;
    virtual DecodeResult decode(
        const std::uint8_t* input,
        std::size_t inputLength,
        char32_t* output,
        std::size_t outputCapacity) const = 0;
};
}
#endif