#ifndef A2B_MAIN_DISPLAYS_HPP
#define A2B_MAIN_DISPLAYS_HPP

#include <cstddef>
#include "hardware/CharacterView.hpp"

namespace Displays {
void init();

a2b::CharacterView* const* views();
std::size_t viewCount();
void sleep();
void setServerAddress(const char* serverAddress, bool redraw);
void showIdleScreen();
}
#endif
