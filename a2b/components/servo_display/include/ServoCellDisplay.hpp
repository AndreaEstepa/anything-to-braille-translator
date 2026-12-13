#ifndef A2B_HARDWARE_SERVO_CELL_DISPLAY_HPP
#define A2B_HARDWARE_SERVO_CELL_DISPLAY_HPP

#include <cstdint>
#include "driver/gpio.h"
#include "hardware/DisplayActuator.hpp"

namespace a2b {

// Single Braille cell made of 2 servos, one per column: the left one shows
// dots 1-2-3 and the right one dots 4-5-6. Each column has 8 combinations
// (dot 1 = 1, dot 2 = 2, dot 3 = 4; same for 4-5-6), spread evenly over the
// pulse range: 0 = all dots lowered (minPulseUs), 7 = all raised (maxPulseUs).
// render() accepts exactly one cell; a blank cell lowers every dot.
//
// A mirrored wheel has its sectors in the opposite direction, so its column
// value v uses the pulse of value 7 - v: 0 degrees shows sector 7.
// A wheel with its dots upside down shows the top dot at the bottom, so the
// column is turned over before choosing the sector (1 <-> 4, 3 <-> 6).
class ServoCellDisplay final : public DisplayActuator {
public:
    struct Config {
        gpio_num_t leftGpio;     // dots 1-2-3
        gpio_num_t rightGpio;    // dots 4-5-6
        std::uint32_t minPulseUs; // column value 0 (0 degrees)
        std::uint32_t maxPulseUs; // column value 7 (154 degrees on the wheels)
        bool leftMirrored;        // left wheel turns the opposite way
        bool rightMirrored;       // right wheel turns the opposite way
        bool leftUpsideDown;      // left wheel shows dot 3 where dot 1 goes
        bool rightUpsideDown;     // right wheel shows dot 6 where dot 4 goes
    };

    static constexpr std::uint8_t kColumnValues = 8;

    explicit ServoCellDisplay(const Config& config);

    DisplayStatus init();
    DisplayStatus render(const BrailleCell* cells, std::size_t cellCount) override;

    // Stops the pulses so the servos stop holding their position (power
    // saving, light sleep); the next render() starts them again.
    void sleep() override;

    // Column value (0-7) to servo pulse width; public so it can be tested.
    std::uint32_t pulseForColumn(std::uint8_t columnValue, bool mirrored = false) const;

private:
    DisplayStatus setPulse(int channel, std::uint32_t pulseUs);
    static std::uint8_t turnOver(std::uint8_t columnValue);

    Config config_;
    bool initialized_ = false;
};
}
#endif
