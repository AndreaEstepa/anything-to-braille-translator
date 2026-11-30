#include "ConsoleLineReader.hpp"

#include <cstdint>
#include "driver/uart.h"
#include "driver/uart_vfs.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "sdkconfig.h"

namespace {
constexpr char kLogTag[] = "console";
constexpr uart_port_t kPort = static_cast<uart_port_t>(CONFIG_ESP_CONSOLE_UART_NUM);
constexpr int kRxBufferSize = 256;
constexpr std::uint8_t kBackspace = 0x08;
constexpr std::uint8_t kDelete = 0x7F;
constexpr std::uint8_t kEscape = 0x1B;

bool isUtf8Continuation(char byte) {
    return (static_cast<std::uint8_t>(byte) & 0xC0) == 0x80;
}
}

bool ConsoleLineReader::init() {
    if (!uart_is_driver_installed(kPort)) {
        const esp_err_t result = uart_driver_install(kPort, kRxBufferSize, 0, 0, nullptr, 0);
        if (result != ESP_OK) {
            ESP_LOGE(kLogTag, "UART driver installation failed (%s)", esp_err_to_name(result));
            return false;
        }
    }
    // stdout (printf, logs) goes through the same driver as the echo.
    uart_vfs_dev_use_driver(kPort);
    return true;
}

bool ConsoleLineReader::readLine(char* buffer, std::size_t capacity, std::size_t& length) {
    length = 0;
    bool overflow = false;

    while (true) {
        std::uint8_t byte = 0;
        if (uart_read_bytes(kPort, &byte, 1, portMAX_DELAY) != 1)
            continue;

        if (muted_.load()) {
            length = 0;
            overflow = false;
            lastWasCarriageReturn_ = false;
            escapeState_ = EscapeState::None;
            continue;
        }

        if (consumeEscapeSequence(byte))
            continue;

        // Accept CR, LF or CRLF as Enter.
        if (byte == '\n' && lastWasCarriageReturn_) {
            lastWasCarriageReturn_ = false;
            continue;
        }
        lastWasCarriageReturn_ = byte == '\r';

        if (byte == '\r' || byte == '\n') {
            echo("\r\n", 2);
            buffer[length] = '\0';
            return !overflow;
        }
        if (byte == kBackspace || byte == kDelete) {
            if (length > 0 && !overflow) {
                do {
                    --length;
                } while (length > 0 && isUtf8Continuation(buffer[length]));
                echo("\b \b", 3);
            }
            continue;
        }
        if (byte < 0x20)
            continue;
        if (overflow || length + 1 >= capacity) {
            overflow = true;
            continue;
        }
        buffer[length++] = static_cast<char>(byte);
        echo(reinterpret_cast<const char*>(&byte), 1);
    }
}

void ConsoleLineReader::discardPending() {
    uart_flush_input(kPort);
    lastWasCarriageReturn_ = false;
    escapeState_ = EscapeState::None;
}

// ESC [ ... final  (CSI, e.g. arrows "ESC [ A", Supr "ESC [ 3 ~")
// ESC O final      (SS3, e.g. F1 or arrows in some terminals)
// ESC x            (any other two-byte sequence)
bool ConsoleLineReader::consumeEscapeSequence(unsigned char byte) {
    switch (escapeState_) {
    case EscapeState::None:
        if (byte != kEscape)
            return false;
        escapeState_ = EscapeState::Escape;
        return true;
    case EscapeState::Escape:
        escapeState_ = (byte == '[' || byte == 'O') ? EscapeState::Sequence : EscapeState::None;
        return true;
    case EscapeState::Sequence:
        if (byte >= 0x40 && byte <= 0x7E)
            escapeState_ = EscapeState::None;
        return true;
    }
    return false;
}

void ConsoleLineReader::echo(const char* text, std::size_t length) {
    uart_write_bytes(kPort, text, length);
}
