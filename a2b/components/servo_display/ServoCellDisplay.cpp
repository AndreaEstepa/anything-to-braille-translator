#include "ServoCellDisplay.hpp"

#include "driver/ledc.h"

namespace a2b {
namespace {
// Standard hobby servo signal: one pulse every 20 ms.
constexpr std::uint32_t kFrequencyHz = 50;
constexpr std::uint32_t kPeriodUs = 1000000 / kFrequencyHz;
constexpr ledc_timer_bit_t kResolution = LEDC_TIMER_14_BIT; // ~1.2 us per step
constexpr std::uint32_t kMaxDuty = (1u << kResolution) - 1;
constexpr ledc_mode_t kSpeedMode = LEDC_LOW_SPEED_MODE;
constexpr ledc_timer_t kTimer = LEDC_TIMER_0;
constexpr ledc_channel_t kLeftChannel = LEDC_CHANNEL_0;
constexpr ledc_channel_t kRightChannel = LEDC_CHANNEL_1;
}

ServoCellDisplay::ServoCellDisplay(const Config& config) : config_(config) {}

DisplayStatus ServoCellDisplay::init() {
    if (initialized_)
        return DisplayStatus::Success;
    if (!GPIO_IS_VALID_OUTPUT_GPIO(config_.leftGpio) || !GPIO_IS_VALID_OUTPUT_GPIO(config_.rightGpio) ||
        config_.leftGpio == config_.rightGpio || config_.minPulseUs >= config_.maxPulseUs ||
        config_.maxPulseUs >= kPeriodUs)
        return DisplayStatus::InvalidArgument;

    ledc_timer_config_t timer = {};
    timer.speed_mode = kSpeedMode;
    timer.duty_resolution = kResolution;
    timer.timer_num = kTimer;
    timer.freq_hz = kFrequencyHz;
    timer.clk_cfg = LEDC_AUTO_CLK;
    if (ledc_timer_config(&timer) != ESP_OK)
        return DisplayStatus::HardwareError;

    // Start with every dot lowered so the servos do not jump on the first cell.
    const std::uint32_t lowered[] = {pulseForColumn(0, config_.leftMirrored),
                                     pulseForColumn(0, config_.rightMirrored)};
    const gpio_num_t pins[] = {config_.leftGpio, config_.rightGpio};
    const ledc_channel_t channels[] = {kLeftChannel, kRightChannel};
    for (int index = 0; index < 2; ++index) {
        ledc_channel_config_t channel = {};
        channel.gpio_num = pins[index];
        channel.speed_mode = kSpeedMode;
        channel.channel = channels[index];
        channel.intr_type = LEDC_INTR_DISABLE;
        channel.timer_sel = kTimer;
        channel.duty = lowered[index] * kMaxDuty / kPeriodUs;
        channel.hpoint = 0;
        if (ledc_channel_config(&channel) != ESP_OK)
            return DisplayStatus::HardwareError;
    }

    initialized_ = true;
    return DisplayStatus::Success;
}

DisplayStatus ServoCellDisplay::render(const BrailleCell* cells, std::size_t cellCount) {
    if (cells == nullptr || cellCount != 1)
        return DisplayStatus::InvalidArgument;
    if (!initialized_)
        return DisplayStatus::HardwareError;

    const std::uint8_t pattern = cells[0].pattern();
    std::uint8_t leftColumn = pattern & 0x07;
    std::uint8_t rightColumn = (pattern >> 3) & 0x07;
    if (config_.leftUpsideDown)
        leftColumn = turnOver(leftColumn);
    if (config_.rightUpsideDown)
        rightColumn = turnOver(rightColumn);
    const DisplayStatus left = setPulse(kLeftChannel, pulseForColumn(leftColumn, config_.leftMirrored));
    if (left != DisplayStatus::Success)
        return left;
    return setPulse(kRightChannel, pulseForColumn(rightColumn, config_.rightMirrored));
}

// Swaps the top and bottom dots of a column; the middle one stays.
std::uint8_t ServoCellDisplay::turnOver(std::uint8_t columnValue) {
    return static_cast<std::uint8_t>(((columnValue & 1) << 2) | (columnValue & 2) | ((columnValue >> 2) & 1));
}

void ServoCellDisplay::sleep() {
    if (!initialized_)
        return;
    ledc_stop(kSpeedMode, kLeftChannel, 0);
    ledc_stop(kSpeedMode, kRightChannel, 0);
}

std::uint32_t ServoCellDisplay::pulseForColumn(std::uint8_t columnValue, bool mirrored) const {
    if (columnValue >= kColumnValues)
        columnValue = kColumnValues - 1;
    const std::uint32_t steps = mirrored ? kColumnValues - 1 - columnValue : columnValue;
    const std::uint32_t span = config_.maxPulseUs - config_.minPulseUs;
    return config_.minPulseUs + span * steps / (kColumnValues - 1);
}

DisplayStatus ServoCellDisplay::setPulse(int channel, std::uint32_t pulseUs) {
    const auto ledcChannel = static_cast<ledc_channel_t>(channel);
    const std::uint32_t duty = pulseUs * kMaxDuty / kPeriodUs;
    if (ledc_set_duty(kSpeedMode, ledcChannel, duty) != ESP_OK || ledc_update_duty(kSpeedMode, ledcChannel) != ESP_OK)
        return DisplayStatus::HardwareError;
    return DisplayStatus::Success;
}
}
