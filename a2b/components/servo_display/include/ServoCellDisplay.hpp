#ifndef A2B_HARDWARE_SERVO_CELL_DISPLAY_HPP
#define A2B_HARDWARE_SERVO_CELL_DISPLAY_HPP

#include <cstdint>
#include "driver/gpio.h"
#include "hardware/DisplayActuator.hpp"

namespace a2b {
class ServoCellDisplay final : public DisplayActuator {
public:
    struct Config {
        gpio_num_t leftGpio;     //1-2-3
        gpio_num_t rightGpio;    //4-5-6
        std::uint32_t minPulseUs; //0grados
        std::uint32_t maxPulseUs; //154grados
        bool leftMirrored;
        bool rightMirrored;
        bool leftUpsideDown;
        bool rightUpsideDown;
    };

    static constexpr std::uint8_t kColumnValues = 8;

    explicit ServoCellDisplay(const Config& config);

    DisplayStatus init();
    DisplayStatus render(const BrailleCell* cells, std::size_t cellCount) override;

    void sleep() override;
    std::uint32_t pulseForColumn(std::uint8_t columnValue, bool mirrored = false) const;

private:
    DisplayStatus setPulse(int channel, std::uint32_t pulseUs);
    static std::uint8_t turnOver(std::uint8_t columnValue);

    Config config_;
    bool initialized_ = false;
};
}
#endif
