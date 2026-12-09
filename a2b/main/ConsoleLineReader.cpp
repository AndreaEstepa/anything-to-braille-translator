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

void echo(const char* text, std::size_t length) {
    uart_write_bytes(kPort, text, length);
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

void ConsoleLineReader::readLine(const char*& line, std::size_t& length) {
    while (true) {
        std::uint8_t byte = 0;
        if (uart_read_bytes(kPort, &byte, 1, portMAX_DELAY) != 1)
            continue;
        if (onByte_ != nullptr)
            onByte_();
        if (muted_.load()) {
            editor_.reset();
            continue;
        }

        const LineEditor::Event event = editor_.feed(byte);
        switch (event) {
        case LineEditor::Event::None:
            break;
        case LineEditor::Event::Echo:
            echo(reinterpret_cast<const char*>(&byte), 1);
            break;
        case LineEditor::Event::Erase:
            echo("\b \b", 3);
            break;
        case LineEditor::Event::Line:
            echo("\r\n", 2);
            line = editor_.line();
            length = editor_.length();
            return;
        case LineEditor::Event::LineTooLong:
            echo("\r\n", 2);
            ESP_LOGE(kLogTag, "%s", LineEditor::kTooLongMessage);
            break;
        }
    }
}
