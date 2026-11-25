#include "RemoteConsole.hpp"

#include "ConsoleOutput.hpp"

#include <cstdarg>
#include <cstdio>
#include <cstring>
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "lwip/sockets.h"
#include "mdns.h"

namespace {
constexpr char kLogTag[] = "remote";

// Output history: everything written goes into this ring; the server task
// sends it to the client from its own read position. Writers never touch the
// network, so logging from any task (even Wi-Fi's own) cannot block on it.
constexpr std::size_t kHistorySize = 8192;
char s_ring[kHistorySize];
std::uint32_t s_written = 0; // total bytes ever written (ring index = % size)
SemaphoreHandle_t s_ringMutex = nullptr;
TaskHandle_t s_serverTask = nullptr;

vprintf_like_t s_originalVprintf = nullptr;
char s_logLine[256]; // protected by s_ringMutex

RemoteConsole::LineHandler s_onLine = nullptr;
std::uint16_t s_port = 0;

void append(const char* data, std::size_t length) {
    for (std::size_t i = 0; i < length; ++i)
        s_ring[(s_written + i) % kHistorySize] = data[i];
    s_written += length;
}

// ESP_LOG goes to the serial port as before and is also copied to the ring.
int logVprintf(const char* format, va_list args) {
    if (s_ringMutex != nullptr && xSemaphoreTake(s_ringMutex, pdMS_TO_TICKS(20)) == pdTRUE) {
        va_list copy;
        va_copy(copy, args);
        const int n = std::vsnprintf(s_logLine, sizeof(s_logLine), format, copy);
        va_end(copy);
        if (n > 0)
            append(s_logLine, static_cast<std::size_t>(n) < sizeof(s_logLine) ? n : sizeof(s_logLine) - 1);
        xSemaphoreGive(s_ringMutex);
        if (s_serverTask != nullptr)
            xTaskNotifyGive(s_serverTask);
    }
    return s_originalVprintf(format, args);
}

// Copies pending output for a client at readPos; returns the byte count.
std::size_t takePending(std::uint32_t& readPos, char* out, std::size_t capacity) {
    xSemaphoreTake(s_ringMutex, portMAX_DELAY);
    if (s_written - readPos > kHistorySize)
        readPos = s_written - kHistorySize; // client too slow: older output lost
    std::size_t count = s_written - readPos;
    if (count > capacity)
        count = capacity;
    for (std::size_t i = 0; i < count; ++i)
        out[i] = s_ring[(readPos + i) % kHistorySize];
    readPos += count;
    xSemaphoreGive(s_ringMutex);
    return count;
}

bool sendAll(int sock, const char* data, std::size_t length) {
    while (length > 0) {
        const int sent = send(sock, data, length, 0);
        if (sent <= 0)
            return false;
        data += sent;
        length -= static_cast<std::size_t>(sent);
    }
    return true;
}

// Typed input: CR, LF or CRLF end a line; backspace edits; escape sequences
// (arrows...) are dropped. Clients that send a whole line at once (nc) echo
// it themselves; character-by-character clients (idf.py monitor) get an echo.
class LineEditor {
public:
    void reset() {
        length_ = 0;
        lastWasCr_ = false;
        escape_ = 0;
    }

    void feed(int sock, const char* data, std::size_t count) {
        const bool echo = count == 1;
        for (std::size_t i = 0; i < count; ++i) {
            const unsigned char c = static_cast<unsigned char>(data[i]);
            if (escape_ == 1) { escape_ = (c == '[' || c == 'O') ? 2 : 0; continue; }
            if (escape_ == 2) { if (c >= 0x40 && c <= 0x7E) escape_ = 0; continue; }
            if (c == 0x1B) { escape_ = 1; continue; }

            if (c == '\n' && lastWasCr_) { lastWasCr_ = false; continue; }
            lastWasCr_ = c == '\r';
            if (c == '\r' || c == '\n') {
                if (echo)
                    sendAll(sock, "\r\n", 2);
                buffer_[length_] = '\0';
                if (s_onLine != nullptr)
                    s_onLine(buffer_, length_);
                length_ = 0;
                continue;
            }
            if (c == 0x08 || c == 0x7F) {
                if (length_ > 0) {
                    do {
                        --length_;
                    } while (length_ > 0 && (static_cast<unsigned char>(buffer_[length_]) & 0xC0) == 0x80);
                    if (echo)
                        sendAll(sock, "\b \b", 3);
                }
                continue;
            }
            if (c < 0x20 || length_ + 1 >= sizeof(buffer_))
                continue;
            buffer_[length_++] = static_cast<char>(c);
            if (echo)
                sendAll(sock, reinterpret_cast<const char*>(&c), 1);
        }
    }

private:
    char buffer_[129];
    std::size_t length_ = 0;
    bool lastWasCr_ = false;
    int escape_ = 0;
};

int openListener(std::uint16_t port) {
    const int sock = socket(AF_INET, SOCK_STREAM, IPPROTO_IP);
    if (sock < 0)
        return -1;
    int yes = 1;
    setsockopt(sock, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(yes));
    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = htonl(INADDR_ANY);
    address.sin_port = htons(port);
    if (bind(sock, reinterpret_cast<sockaddr*>(&address), sizeof(address)) != 0 || listen(sock, 1) != 0) {
        close(sock);
        return -1;
    }
    return sock;
}

void configureClient(int sock) {
    // Detect a client that vanished (PC asleep, Wi-Fi lost) within ~20 s.
    int yes = 1, idle = 10, interval = 5, count = 2;
    setsockopt(sock, SOL_SOCKET, SO_KEEPALIVE, &yes, sizeof(yes));
    setsockopt(sock, IPPROTO_TCP, TCP_KEEPIDLE, &idle, sizeof(idle));
    setsockopt(sock, IPPROTO_TCP, TCP_KEEPINTVL, &interval, sizeof(interval));
    setsockopt(sock, IPPROTO_TCP, TCP_KEEPCNT, &count, sizeof(count));
    setsockopt(sock, IPPROTO_TCP, TCP_NODELAY, &yes, sizeof(yes));
    timeval timeout{.tv_sec = 2, .tv_usec = 0};
    setsockopt(sock, SOL_SOCKET, SO_SNDTIMEO, &timeout, sizeof(timeout));
}

void serverTask(void*) {
    const int listener = openListener(s_port);
    if (listener < 0) {
        ESP_LOGE(kLogTag, "No se pudo abrir el puerto %u", static_cast<unsigned>(s_port));
        vTaskDelete(nullptr);
        return;
    }
    ESP_LOGI(kLogTag, "Monitor por Wi-Fi: idf.py -p socket://a2b.local:%u monitor  (o: nc a2b.local %u)",
             static_cast<unsigned>(s_port), static_cast<unsigned>(s_port));

    static char chunk[512];
    static LineEditor editor;
    int client = -1;
    std::uint32_t readPos = 0;

    while (true) {
        fd_set readable;
        FD_ZERO(&readable);
        FD_SET(listener, &readable);
        int maxFd = listener;
        if (client >= 0) {
            FD_SET(client, &readable);
            if (client > maxFd)
                maxFd = client;
        }
        timeval wait{.tv_sec = 0, .tv_usec = 50000};
        select(maxFd + 1, &readable, nullptr, nullptr, &wait);

        if (FD_ISSET(listener, &readable)) {
            sockaddr_in peer{};
            socklen_t peerLength = sizeof(peer);
            const int incoming = accept(listener, reinterpret_cast<sockaddr*>(&peer), &peerLength);
            if (incoming >= 0) {
                if (client >= 0) {
                    sendAll(client, "\r\n[monitor: otra conexion ha tomado el relevo]\r\n", 49);
                    close(client);
                }
                client = incoming;
                configureClient(client);
                editor.reset();
                char ip[16];
                inet_ntoa_r(peer.sin_addr, ip, sizeof(ip));
                ESP_LOGI(kLogTag, "Monitor conectado desde %s", ip);
                // Replay the history, starting at a line boundary.
                xSemaphoreTake(s_ringMutex, portMAX_DELAY);
                readPos = s_written > kHistorySize ? s_written - kHistorySize : 0;
                if (s_written > kHistorySize) {
                    while (readPos < s_written && s_ring[readPos % kHistorySize] != '\n')
                        ++readPos;
                }
                xSemaphoreGive(s_ringMutex);
                static const char kBanner[] = "\r\n=== a2b: monitor por Wi-Fi (ultimas lineas) ===\r\n";
                sendAll(client, kBanner, sizeof(kBanner) - 1);
            }
        }

        if (client >= 0 && FD_ISSET(client, &readable)) {
            const int received = recv(client, chunk, sizeof(chunk), 0);
            if (received <= 0) {
                ESP_LOGI(kLogTag, "Monitor desconectado");
                close(client);
                client = -1;
                continue;
            }
            editor.feed(client, chunk, static_cast<std::size_t>(received));
        }

        if (client >= 0) {
            std::size_t count;
            while ((count = takePending(readPos, chunk, sizeof(chunk))) > 0) {
                if (!sendAll(client, chunk, count)) {
                    close(client);
                    client = -1;
                    break;
                }
            }
        } else {
            // No client: just wait for activity (output or a connection).
            ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(200));
        }
    }
}
}

namespace RemoteConsole {

void init() {
    if (s_ringMutex != nullptr)
        return;
    s_ringMutex = xSemaphoreCreateMutex();
    if (s_ringMutex == nullptr)
        return;
    s_originalVprintf = esp_log_set_vprintf(logVprintf);
    ConsoleOutput::setMirror(write);
}

bool start(std::uint16_t port, LineHandler onLine) {
    if (s_ringMutex == nullptr || s_serverTask != nullptr)
        return false;
    s_port = port;
    s_onLine = onLine;
    if (mdns_service_add("a2b monitor", "_a2b-monitor", "_tcp", port, nullptr, 0) != ESP_OK)
        ESP_LOGW(kLogTag, "No se pudo anunciar el monitor por mDNS");
    return xTaskCreate(serverTask, "a2b_remote", 4096, nullptr, 4, &s_serverTask) == pdPASS;
}

void write(const char* data, std::size_t length) {
    if (s_ringMutex == nullptr || length == 0)
        return;
    if (xSemaphoreTake(s_ringMutex, pdMS_TO_TICKS(20)) != pdTRUE)
        return;
    append(data, length);
    xSemaphoreGive(s_ringMutex);
    if (s_serverTask != nullptr)
        xTaskNotifyGive(s_serverTask);
}

}
