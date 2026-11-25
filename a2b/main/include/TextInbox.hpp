#ifndef A2B_MAIN_TEXT_INBOX_HPP
#define A2B_MAIN_TEXT_INBOX_HPP

#include <cstddef>
#include <cstdint>
#include "freertos/FreeRTOS.h"

// Single queue of texts to show in Braille, whatever their source, so that
// the views are only used by the task that receives from it. It also owns the
// rule for typed lines: they are dropped while a text is being shown.
namespace TextInbox {

// A text from the PC (e.g. OCR result); the server splits longer texts.
constexpr std::size_t kMaxMessageBytes = 1024;
// A line typed in the serial console or in the Wi-Fi monitor.
constexpr std::size_t kMaxLineBytes = 128;

enum class Source : std::uint8_t { Console, RemoteConsole, PcServer };

struct Message {
    Source source;
    std::size_t length;
    char text[kMaxMessageBytes + 1];
};

bool init();

// Queues a copy of text. Typed lines (Console, RemoteConsole) are rejected if
// longer than kMaxLineBytes or while busy. Thread-safe; waits up to `wait`
// for room in the queue. Returns true if queued.
bool submit(Source source, const char* text, std::size_t length, TickType_t wait);

bool receive(Message& message, TickType_t wait);

// Set by the receiving task while it shows a text.
void setBusy(bool busy);

}
#endif
