#ifndef A2B_MAIN_POWER_SAVER_HPP
#define A2B_MAIN_POWER_SAVER_HPP

#include <cstdint>

// Power saving after a period without input. The board then goes into
// automatic light sleep: the CPU sleeps whenever it is idle but Wi-Fi stays
// connected (modem sleep), so the board wakes up on its own when:
//
//   - a text arrives from the PC server (phone web page) or the Wi-Fi monitor,
//   - a key is pressed in the serial monitor (that first key is lost: it only
//     wakes the board up).
//
// Turning the displays off is up to the caller (see app_main).
namespace PowerSaver {

// Enables power management and the UART wake-up. idleTimeoutMs: time without
// activity before sleeping. Call once, after the console UART driver is
// installed. Returns false if power management could not be enabled (the
// board then simply never sleeps).
bool init(std::uint32_t idleTimeoutMs);

// Something happened (text received, key pressed...): restarts the idle
// count and wakes the board up if it was asleep. Thread-safe, not from ISRs.
void activity();

// While on, the board does not go to sleep (e.g. during an OTA download).
// Turning it on wakes the board up; turning it off restarts the idle count.
void keepAwake(bool on);

// True once idleTimeoutMs have passed since the last activity (while awake).
bool idleTimeoutElapsed();

// Allows light sleep until the next activity(). Returns false if some
// activity happened in the meantime and the board stays awake.
bool sleep();

bool isAsleep();

}
#endif
