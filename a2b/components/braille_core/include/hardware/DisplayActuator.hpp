#ifndef A2B_HARDWARE_DISPLAY_ACTUATOR_HPP
#define A2B_HARDWARE_DISPLAY_ACTUATOR_HPP

#include <cstddef>
#include <cstdint>
#include "core/BrailleCell.hpp"

namespace a2b {

enum class DisplayStatus : std::uint8_t {Success, InvalidArgument, HardwareError};

class DisplayActuator {
public:
    virtual ~DisplayActuator() = default;
    virtual DisplayStatus render(const BrailleCell* cells, std::size_t cellCount) = 0;
    // Power saving: stops driving the display until the next render().
    virtual void sleep() {}
};
}
#endif