#ifndef DISPLAYACTUATOR_HPP
#define DISPLAYACTUATOR_HPP

#include <cstddef>
#include <cstdint>
#include "BrailleCell.hpp"

namespace a2b {

enum class DisplayStatus : std::uint8_t {Success, InvalidArgument, HardwareError};

class DisplayActuator {
public:
    virtual ~DisplayActuator() = default;
    virtual DisplayStatus render(const BrailleCell* cells,std::size_t cellCount) = 0;};
}
#endif