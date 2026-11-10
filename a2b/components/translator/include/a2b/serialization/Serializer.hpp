#ifndef A2B_SERIALIZATION_SERIALIZER_HPP
#define A2B_SERIALIZATION_SERIALIZER_HPP

#include <cstddef>
#include <cstdint>
#include "a2b/core/BrailleCell.hpp"

namespace a2b {

enum class SerializeStatus : std::uint8_t {Success, InvalidArgument, OutputTooSmall,SizeOverflow};

struct SerializeResult {
    SerializeStatus status;
    std::size_t bytesWritten;
    std::size_t requiredCapacity;
};

class Serializer {
public:
    virtual ~Serializer() = default;
    virtual SerializeResult serialize(
        const BrailleCell* cells,
        std::size_t cellCount,
        char* output,
        std::size_t outputCapacity) const = 0;
};
}
#endif