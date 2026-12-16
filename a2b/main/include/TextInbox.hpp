#ifndef A2B_MAIN_TEXT_INBOX_HPP
#define A2B_MAIN_TEXT_INBOX_HPP

#include <cstddef>
#include <cstdint>
#include "freertos/FreeRTOS.h"
namespace TextInbox {
constexpr std::size_t kMaxMessageBytes = 1024;
enum class Source : std::uint8_t { Console, RemoteConsole, PcServer, ThingsBoard };

struct Message {
    Source source;
    std::size_t length;
    char text[kMaxMessageBytes + 1];
};

bool init();
bool submit(Source source, const char* text, std::size_t length, TickType_t wait);
bool receive(Message& message, TickType_t wait);
void setBusy(bool busy);

}
#endif
