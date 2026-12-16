#ifndef A2B_OLED_DISPLAY_HPP
#define A2B_OLED_DISPLAY_HPP

#include <cstddef>
#include <cstdint>
#include "core/BrailleCell.hpp"
#include "hardware/CharacterView.hpp"

namespace a2b {
class OledDisplay final : public CharacterView {
public:
    struct Config {
        int sdaGpio;
        int sclGpio;
        int resetGpio;
        int width;
        int height;
        bool flip;
    };

    explicit OledDisplay(const Config& config);

    bool init();
    void show(const CharacterStep& step) override;
    void clear() override;
    void setIdleLines(const char* line1, const char* line2 = nullptr, const char* line3 = nullptr);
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
