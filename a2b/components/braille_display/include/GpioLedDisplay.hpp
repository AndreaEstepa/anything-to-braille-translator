#ifndef A2B_HARDWARE_GPIO_LED_DISPLAY_HPP
#define A2B_HARDWARE_GPIO_LED_DISPLAY_HPP

#include <array>
#include "driver/gpio.h"
#include "hardware/DisplayActuator.hpp"

namespace a2b {

// Single Braille cell made of 6 LEDs, one GPIO per dot (active high:
// GPIO -> resistor -> LED anode, cathode -> GND).
// render() accepts exactly one cell; render a blank cell to switch all LEDs off.
class GpioLedDisplay final : public DisplayActuator {
public:
    static constexpr std::size_t kDotCount = 6;
    using DotPins = std::array<gpio_num_t, kDotCount>; // index 0 = dot 1

    explicit GpioLedDisplay(const DotPins& dotPins);

    DisplayStatus init();
    DisplayStatus render(const BrailleCell* cells, std::size_t cellCount) override;

private:
    DotPins dotPins_;
    bool initialized_ = false;
};
}
#endif
