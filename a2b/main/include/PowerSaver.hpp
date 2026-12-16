#ifndef A2B_MAIN_POWER_SAVER_HPP
#define A2B_MAIN_POWER_SAVER_HPP

#include <cstdint>
namespace PowerSaver {
bool init(std::uint32_t idleTimeoutMs);
void activity();
void keepAwake(bool on);
bool idleTimeoutElapsed();
bool sleep();
bool isAsleep();
}
#endif