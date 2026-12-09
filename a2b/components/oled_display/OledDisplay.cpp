#include "OledDisplay.hpp"

#include <cstdio>
#include <cstring>
#include "esp_log.h"
#include "ssd1306.h"
#include "font8x8_basic.h"

#if !CONFIG_I2C_INTERFACE
#error "OledDisplay needs the I2C interface (menuconfig: SSD1306 Configuration > Interface)"
#endif

namespace a2b {
namespace {
constexpr char kLogTag[] = "oled";
constexpr int kFontSize = 8;
constexpr int kGlyphScale = 3;   // source character and '=' are 24x24 px
constexpr int kCellGap = 10;     // horizontal space between two cells
constexpr int kProbeTimeoutMs = 50;
SSD1306_t panel;
}

OledDisplay::OledDisplay(const Config& config) : config_(config) {
    // Dot geometry: a cell is 2 columns x 3 rows of dots.
    if (config_.height >= 64) {
        dotRadius_ = 4;
        dotPitch_ = 13;
    } else {
        dotRadius_ = 3;
        dotPitch_ = 10;
    }
}

bool OledDisplay::init() {
    if (busReady_)
        return connected_;
    std::memset(&panel, 0, sizeof(panel));
    ESP_LOGI(kLogTag, "OLED I2C SDA=%d SCL=%d RESET=%d %dx%d", config_.sdaGpio, config_.sclGpio, config_.resetGpio, config_.width, config_.height);
    i2c_master_init(&panel, config_.sdaGpio, config_.sclGpio, config_.resetGpio);
    busReady_ = true;

    if (!ensureConnected()) {
        ESP_LOGW(kLogTag, "OLED not found; it will be used as soon as it is connected");
        return false;
    }
    clear();
    return true;
}

// Probes the panel before each frame so a loose cable does not flood the
// console with I2C errors, and reconfigures it when it comes back.
bool OledDisplay::ensureConnected() {
    if (!busReady_)
        return false;
    if (i2c_master_probe(panel._i2c_bus_handle, I2C_ADDRESS, kProbeTimeoutMs) != ESP_OK) {
        if (connected_)
            ESP_LOGW(kLogTag, "OLED disconnected");
        connected_ = false;
        return false;
    }
    if (!connected_) {
        // The panel loses its configuration when it is powered off.
        panel._flip = config_.flip;
        connected_ = ssd1306_init(&panel, config_.width, config_.height) == ESP_OK;
        panelOff_ = false; // ssd1306_init() turns the panel on
        if (connected_)
            ssd1306_contrast(&panel, 0xff);
    }
    return connected_;
}

void OledDisplay::show(const CharacterStep& step) {
    if (!ensureConnected())
        return;
    clearFrame();

    int top = 2;
    if (config_.height >= 64) {
        char counter[24];
        std::snprintf(counter, sizeof(counter), "%u/%u", static_cast<unsigned>(step.position), static_cast<unsigned>(step.total));
        drawText(0, 0, counter, 1);
        top = 20;
    }

    const int cellHeight = 2 * dotPitch_ + 2 * dotRadius_ + 1;
    const int cellWidth = dotPitch_ + 2 * dotRadius_ + 1;
    const int glyphSize = kFontSize * kGlyphScale;
    const int glyphTop = top + (cellHeight - glyphSize) / 2;

    drawChar(2, glyphTop, step.source, kGlyphScale);
    drawChar(2 + glyphSize + 4, glyphTop, U'=', kGlyphScale);

    int x = 2 + 2 * glyphSize + 10;
    for (std::size_t i = 0; i < step.cellCount && x + cellWidth <= config_.width; ++i) {
        drawCell(x, top, step.cells[i]);
        x += cellWidth + kCellGap;
    }
    flush();
}

void OledDisplay::clear() {
    if (!ensureConnected())
        return;
    clearFrame();
    // 64 px: "a2b" in big letters and three lines below. 32 px: only the lines.
    int y = 0;
    if (config_.height >= 64) {
        drawText(0, 0, "a2b", 2);
        y = 24;
    }
    for (const char* line : idleLines_) {
        drawText(0, y, line, 1);
        y += 12;
    }
    flush();
}

void OledDisplay::setIdleLines(const char* line1, const char* line2, const char* line3) {
    const char* lines[kIdleLineCount] = {line1, line2, line3};
    for (std::size_t i = 0; i < kIdleLineCount; ++i)
        std::snprintf(idleLines_[i], kIdleLineCapacity, "%s", lines[i] != nullptr ? lines[i] : "");
}

void OledDisplay::drawText(int x, int y, const char* text, int scale) {
    for (; *text != '\0'; ++text) {
        drawChar(x, y, static_cast<unsigned char>(*text), scale);
        x += kFontSize * scale;
    }
}

// The font only covers ASCII; anything else is drawn as '?'.
void OledDisplay::drawChar(int x, int y, char32_t codePoint, int scale) {
    const std::uint8_t index = (codePoint >= 0x20 && codePoint < 0x7F) ? static_cast<std::uint8_t>(codePoint) : '?';
    const std::uint8_t* columns = font8x8_basic_tr[index];
    for (int column = 0; column < kFontSize; ++column) {
        for (int row = 0; row < kFontSize; ++row) {
            if ((columns[column] & (1u << row)) == 0)
                continue;
            for (int dx = 0; dx < scale; ++dx)
                for (int dy = 0; dy < scale; ++dy)
                    setPixel(x + column * scale + dx, y + row * scale + dy);
        }
    }
}

// Dots 1-3 in the left column (top to bottom), 4-6 in the right one.
void OledDisplay::drawCell(int x, int y, const BrailleCell& cell) {
    for (std::uint8_t row = 0; row < 3; ++row) {
        const int cy = y + dotRadius_ + row * dotPitch_;
        drawDot(x + dotRadius_, cy, cell.dotIsRaised(row + 1));
        drawDot(x + dotRadius_ + dotPitch_, cy, cell.dotIsRaised(row + 4));
    }
}

void OledDisplay::drawDot(int cx, int cy, bool raised) {
    const int outer = dotRadius_ * dotRadius_ + dotRadius_;
    const int inner = (dotRadius_ - 1) * (dotRadius_ - 1) + (dotRadius_ - 1);
    for (int dy = -dotRadius_; dy <= dotRadius_; ++dy) {
        for (int dx = -dotRadius_; dx <= dotRadius_; ++dx) {
            const int distance = dx * dx + dy * dy;
            if (distance <= outer && (raised || distance > inner))
                setPixel(cx + dx, cy + dy);
        }
    }
}

void OledDisplay::setPixel(int x, int y) {
    if (x < 0 || y < 0 || x >= config_.width || y >= config_.height || x >= 128 || y >= 64)
        return;
    frame_[(y / 8) * 128 + x] |= static_cast<std::uint8_t>(1u << (y % 8));
}

void OledDisplay::sleep() {
    if (!ensureConnected() || panelOff_)
        return;
    ssd1306_display_off(&panel);
    panelOff_ = true;
}

void OledDisplay::clearFrame() {
    std::memset(frame_, 0, sizeof(frame_));
}

void OledDisplay::flush() {
    // ssd1306_show_buffer() reverses the page order when flipped but not the
    // bit order inside each byte (the library's own text functions do).
    if (config_.flip)
        ssd1306_flip(frame_, sizeof(frame_));
    ssd1306_set_buffer(&panel, frame_);
    ssd1306_show_buffer(&panel);
    if (panelOff_) {
        ssd1306_display_on(&panel);
        panelOff_ = false;
    }
}
}
