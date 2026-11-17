#include "GpioLedDisplay.hpp"

namespace a2b {

GpioLedDisplay::GpioLedDisplay(const DotPins& dotPins) : dotPins_(dotPins) {}

DisplayStatus GpioLedDisplay::init() {
    std::uint64_t pinMask = 0;
    for (const gpio_num_t pin : dotPins_) {
        if (!GPIO_IS_VALID_OUTPUT_GPIO(pin))
            return DisplayStatus::InvalidArgument;
        pinMask |= 1ULL << pin;
    }

    gpio_config_t config = {};
    config.pin_bit_mask = pinMask;
    config.mode = GPIO_MODE_OUTPUT;
    config.pull_up_en = GPIO_PULLUP_DISABLE;
    config.pull_down_en = GPIO_PULLDOWN_DISABLE;
    config.intr_type = GPIO_INTR_DISABLE;
    if (gpio_config(&config) != ESP_OK)
        return DisplayStatus::HardwareError;

    initialized_ = true;
    const BrailleCell blank;
    return render(&blank, 1);
}

DisplayStatus GpioLedDisplay::render(const BrailleCell* cells, std::size_t cellCount) {
    if (cells == nullptr || cellCount != 1)
        return DisplayStatus::InvalidArgument;
    if (!initialized_)
        return DisplayStatus::HardwareError;

    for (std::size_t index = 0; index < kDotCount; ++index) {
        const std::uint32_t level = cells[0].dotIsRaised(static_cast<std::uint8_t>(index + 1)) ? 1 : 0;
        if (gpio_set_level(dotPins_[index], level) != ESP_OK)
            return DisplayStatus::HardwareError;
    }
    return DisplayStatus::Success;
}
}
