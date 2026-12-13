#ifndef A2B_OLED_DISPLAY_HPP
#define A2B_OLED_DISPLAY_HPP

#include <cstddef>
#include <cstdint>
#include "core/BrailleCell.hpp"
#include "hardware/CharacterView.hpp"

namespace a2b {

// SSD1306 OLED over I2C (128x64 or 128x32). Shows one source character and
// the Braille cells it produces, e.g. "H = (cell)(cell)", drawn as raised
// (filled) and flat (outlined) dots.
// Only one instance is supported (the panel state lives in OledDisplay.cpp).
class OledDisplay final : public CharacterView {
public:
    struct Config {
        int sdaGpio;
        int sclGpio;
        int resetGpio; // -1 if the module has no reset pin
        int width;
        int height;    // 64 or 32
        bool flip;
    };

    explicit OledDisplay(const Config& config);

    // Sets up the I2C bus. Returns false if the panel does not answer; it is
    // probed again before every frame, so it can be connected later.
    bool init();

    // The "position/total" counter is shown only on 64-pixel-high panels.
    void show(const CharacterStep& step) override;

    // Idle screen shown between sentences: "a2b" and up to three short lines
    // set with setIdleLines() (16 characters fit in a line).
    void clear() override;

    // Lines for the idle screen (e.g. the PC server's address); nullptr or ""
    // leaves a line empty. Takes effect on the next clear().
    void setIdleLines(const char* line1, const char* line2 = nullptr, const char* line3 = nullptr);

    // Turns the panel off (power saving); the next show() or clear() turns it
    // back on.
    void sleep() override;

private:
    bool ensureConnected();
    void drawText(int x, int y, const char* text, int scale);
    void drawChar(int x, int y, char32_t codePoint, int scale);
    void drawCell(int x, int y, const BrailleCell& cell);
    void drawDot(int cx, int cy, bool raised);
    void setPixel(int x, int y);
    void clearFrame();
    void flush();

    Config config_;
    bool busReady_ = false;
    bool connected_ = false;
    bool panelOff_ = false;
    int dotRadius_ = 0;
    int dotPitch_ = 0;
    std::uint8_t frame_[8 * 128] = {};
    static constexpr std::size_t kIdleLineCount = 3;
    static constexpr std::size_t kIdleLineCapacity = 17;
    char idleLines_[kIdleLineCount][kIdleLineCapacity] = {"Escribe texto", "", ""};
};
}
#endif
