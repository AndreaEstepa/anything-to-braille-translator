#ifndef A2B_UTF8_HPP
#define A2B_UTF8_HPP

#include "a2b/encoding/Encoding.hpp"

namespace a2b {

class UTF8 final : public Encoding {
public:
    DecodeResult decode(
        const std::uint8_t* input,
        std::size_t inputLength,
        char32_t* output,
        std::size_t outputCapacity) const override;
};
}
#endif