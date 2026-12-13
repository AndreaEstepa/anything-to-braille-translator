#include "Displays.hpp"

#include <cstdio>
#include <cstring>
#include <iterator>
#include "esp_log.h"
#include "sdkconfig.h"
#include "CellView.hpp"
#include "ConsoleView.hpp"
#include "GpioLedDisplay.hpp"
#include "OledDisplay.hpp"
#include "ServoCellDisplay.hpp"

namespace {
constexpr char kLogTag[] = "a2b";

a2b::OledDisplay* s_oled = nullptr;
a2b::CharacterView* s_views[4] = {};

a2b::GpioLedDisplay& initLeds() {
    static a2b::GpioLedDisplay leds({
        static_cast<gpio_num_t>(CONFIG_A2B_LED_DOT1_GPIO),
        static_cast<gpio_num_t>(CONFIG_A2B_LED_DOT2_GPIO),
        static_cast<gpio_num_t>(CONFIG_A2B_LED_DOT3_GPIO),
        static_cast<gpio_num_t>(CONFIG_A2B_LED_DOT4_GPIO),
        static_cast<gpio_num_t>(CONFIG_A2B_LED_DOT5_GPIO),
        static_cast<gpio_num_t>(CONFIG_A2B_LED_DOT6_GPIO),
    });
    if (leds.init() != a2b::DisplayStatus::Success)
        ESP_LOGE(kLogTag, "LED display initialization failed; continuing without the LEDs");
    return leds;
}

// One servo per column; pins and pulse range from menuconfig.
a2b::ServoCellDisplay& initServos() {
    static a2b::ServoCellDisplay servos({
        .leftGpio = static_cast<gpio_num_t>(CONFIG_A2B_SERVO_LEFT_GPIO),
        .rightGpio = static_cast<gpio_num_t>(CONFIG_A2B_SERVO_RIGHT_GPIO),
        .minPulseUs = CONFIG_A2B_SERVO_MIN_PULSE_US,
        .maxPulseUs = CONFIG_A2B_SERVO_MAX_PULSE_US,
        .leftMirrored = false,
        .rightMirrored = true, // the right wheel is mounted the other way round
        .leftUpsideDown = true, // the left wheel shows dot 3 where dot 1 goes
        .rightUpsideDown = false,
    });
    if (servos.init() != a2b::DisplayStatus::Success)
        ESP_LOGE(kLogTag, "Servo initialization failed; continuing without the servos");
    return servos;
}

// Pins and panel size come from menuconfig: SSD1306 Configuration.
a2b::OledDisplay& initOled() {
    static a2b::OledDisplay oled({
        .sdaGpio = CONFIG_SDA_GPIO,
        .sclGpio = CONFIG_SCL_GPIO,
        .resetGpio = CONFIG_RESET_GPIO,
        .width = 128,
#if CONFIG_SSD1306_128x32
        .height = 32,
#else
        .height = 64,
#endif
#if CONFIG_FLIP
        .flip = true,
#else
        .flip = false,
#endif
    });
    if (!oled.init())
        ESP_LOGE(kLogTag, "OLED initialization failed; continuing without the screen");
    return oled;
}
} // namespace

namespace Displays {

void init() {
    if (s_oled != nullptr)
        return;
    static ConsoleView consoleView;
    static CellView ledView(initLeds(), "leds");
    static CellView servoView(initServos(), "servos");
    s_oled = &initOled();
    s_views[0] = &consoleView;
    s_views[1] = s_oled;
    s_views[2] = &ledView;
    s_views[3] = &servoView;
}

a2b::CharacterView* const* views() {
    return s_views;
}

std::size_t viewCount() {
    return std::size(s_views);
}

void sleep() {
    for (a2b::CharacterView* view : s_views)
        view->sleep();
}

void setServerAddress(const char* serverAddress, bool redraw) {
    if (serverAddress[0] == '\0') {
        s_oled->setIdleLines("Buscando PC...", "Escribe texto", "por consola");
    } else {
        // "192.168.1.37:8000" does not fit in 16 characters: IP and port apart.
        char ip[32];
        std::snprintf(ip, sizeof(ip), "%s", serverAddress);
        char* colon = std::strrchr(ip, ':');
        char portLine[17] = "";
        if (colon != nullptr) {
            *colon = '\0';
            std::snprintf(portLine, sizeof(portLine), "puerto %s", colon + 1);
        }
        s_oled->setIdleLines("Movil: http://", ip, portLine);
    }
    if (redraw)
        showIdleScreen();
}

void showIdleScreen() {
    s_oled->clear();
}

}
