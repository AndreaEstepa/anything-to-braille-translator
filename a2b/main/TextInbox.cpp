#include "TextInbox.hpp"

#include <atomic>
#include <cstring>
#include "esp_log.h"
#include "freertos/queue.h"
#include "freertos/semphr.h"

namespace {
constexpr char kLogTag[] = "inbox";
constexpr UBaseType_t kQueueLength = 4;

QueueHandle_t s_queue = nullptr;
// Messages are ~1 KB: they are staged here (not on the callers' stacks)
// before being copied into the queue.
SemaphoreHandle_t s_stagingMutex = nullptr;
TextInbox::Message s_staging;
std::atomic<bool> s_busy{false};

bool isTypedLine(TextInbox::Source source) {
    return source == TextInbox::Source::Console || source == TextInbox::Source::RemoteConsole;
}
}

namespace TextInbox {

bool init() {
    s_queue = xQueueCreate(kQueueLength, sizeof(Message));
    s_stagingMutex = xSemaphoreCreateMutex();
    return s_queue != nullptr && s_stagingMutex != nullptr;
}

bool submit(Source source, const char* text, std::size_t length, TickType_t wait) {
    if (length == 0)
        return false;
    if (isTypedLine(source)) {
        if (length > kMaxLineBytes) {
            ESP_LOGE(kLogTag, "Input line exceeds %u UTF-8 bytes", static_cast<unsigned>(kMaxLineBytes));
            return false;
        }
        if (s_busy.load()) {
            ESP_LOGW(kLogTag, "Mostrando otro texto; linea descartada");
            return false;
        }
    } else if (length > kMaxMessageBytes) {
        ESP_LOGE(kLogTag, "Texto de mas de %u bytes descartado", static_cast<unsigned>(kMaxMessageBytes));
        return false;
    }

    if (xSemaphoreTake(s_stagingMutex, wait) != pdTRUE) {
        ESP_LOGW(kLogTag, "Cola ocupada; texto descartado");
        return false;
    }
    s_staging.source = source;
    s_staging.length = length;
    std::memcpy(s_staging.text, text, length);
    s_staging.text[length] = '\0';
    const bool queued = xQueueSend(s_queue, &s_staging, wait) == pdTRUE;
    xSemaphoreGive(s_stagingMutex);
    if (!queued)
        ESP_LOGW(kLogTag, "Cola llena; texto descartado");
    return queued;
}

bool receive(Message& message, TickType_t wait) {
    return xQueueReceive(s_queue, &message, wait) == pdTRUE;
}

void setBusy(bool busy) {
    s_busy.store(busy);
}

}
