#ifndef A2B_MAIN_DISPLAYS_HPP
#define A2B_MAIN_DISPLAYS_HPP

#include <cstddef>
#include "hardware/CharacterView.hpp"

// Every output that shows the texts: serial console, OLED, LEDs and servos,
// with their pins from menuconfig. Each hardware display is optional: if one
// fails to start, the others keep working. Only the task that shows the texts
// may use them.
namespace Displays {

// Creates and starts the displays. Call once, before the other functions.
void init();

a2b::CharacterView* const* views();
std::size_t viewCount();

// Power saving: turns every display off; the next text turns them on.
void sleep();

// OLED idle screen: where to open the web page from the phone
// ("192.168.1.37:8000"), or "" while there is no PC server. Drawn at once
// only if redraw (drawing turns the panel on).
void setServerAddress(const char* serverAddress, bool redraw);

// Draws the idle screen again (e.g. after waking up).
void showIdleScreen();

}
#endif
