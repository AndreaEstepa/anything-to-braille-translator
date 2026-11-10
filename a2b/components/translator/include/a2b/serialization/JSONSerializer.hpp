#ifndef A2B_SERIALIZATION_JSON_SERIALIZER_HPP
#define A2B_SERIALIZATION_JSON_SERIALIZER_HPP

#include "a2b/serialization/Serializer.hpp"

namespace a2b {

class JSONSerializer final : public Serializer {
public:
    SerializeResult serialize(
        const BrailleCell* cells,
        std::size_t cellCount,
        char* output,
        std::size_t outputCapacity) const override;
};
}
#endif