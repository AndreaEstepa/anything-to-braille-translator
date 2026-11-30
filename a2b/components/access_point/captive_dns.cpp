#include "captive_dns.hpp"

#include <string.h>

#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "lwip/sockets.h"

static const char *TAG = "CAPTIVE_DNS";

static constexpr uint16_t DNS_PORT = 53;
static constexpr size_t MAX_QUERY_SIZE = 512;
static constexpr size_t HEADER_SIZE = 12;
static constexpr size_t ANSWER_SIZE = 16;
static constexpr uint16_t TYPE_A = 1;

static uint32_t apAddress = 0;

static uint16_t readU16(const uint8_t *data)
{
    return (uint16_t)((data[0] << 8) | data[1]);
}

static void writeU16(uint8_t *data, uint16_t value)
{
    data[0] = (uint8_t)(value >> 8);
    data[1] = (uint8_t)(value & 0xFF);
}

// Turns the query in packet into its response, in place. The buffer must
// have room for ANSWER_SIZE extra bytes. Returns 0 if it must be ignored.
static size_t buildResponse(uint8_t *packet, size_t length)
{
    if (length < HEADER_SIZE || (packet[2] & 0x80) != 0 || readU16(packet + 4) == 0) {
        return 0;
    }

    // Skip the name of the first question.
    size_t offset = HEADER_SIZE;
    while (offset < length && packet[offset] != 0) {
        if ((packet[offset] & 0xC0) != 0) {
            return 0;
        }
        offset += packet[offset] + 1;
    }
    offset += 1;
    if (offset + 4 > length) {
        return 0;
    }

    const bool answerA = readU16(packet + offset) == TYPE_A;
    size_t responseLength = offset + 4;

    packet[2] = (uint8_t)((packet[2] & 0x79) | 0x84);  // response, authoritative, keep RD
    packet[3] = 0x80;                                  // recursion available, no error
    writeU16(packet + 4, 1);                           // one question
    writeU16(packet + 6, answerA ? 1 : 0);
    writeU16(packet + 8, 0);
    writeU16(packet + 10, 0);

    if (answerA) {
        uint8_t *answer = packet + responseLength;
        writeU16(answer, 0xC00C);        // pointer to the question name
        writeU16(answer + 2, TYPE_A);
        writeU16(answer + 4, 1);         // class IN
        writeU16(answer + 6, 0);         // TTL = 60 s
        writeU16(answer + 8, 60);
        writeU16(answer + 10, 4);
        memcpy(answer + 12, &apAddress, 4);
        responseLength += ANSWER_SIZE;
    }
    return responseLength;
}

static void dnsTask(void *)
{
    const int sock = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (sock < 0) {
        ESP_LOGE(TAG, "No se pudo crear el socket");
        vTaskDelete(NULL);
        return;
    }

    struct sockaddr_in address = {};
    address.sin_family = AF_INET;
    address.sin_port = htons(DNS_PORT);
    address.sin_addr.s_addr = htonl(INADDR_ANY);
    if (bind(sock, (struct sockaddr *)&address, sizeof(address)) < 0) {
        ESP_LOGE(TAG, "No se pudo abrir el puerto %u", DNS_PORT);
        close(sock);
        vTaskDelete(NULL);
        return;
    }

    ESP_LOGI(TAG, "Servidor DNS del portal cautivo iniciado");

    uint8_t packet[MAX_QUERY_SIZE + ANSWER_SIZE];
    while (true) {
        struct sockaddr_in client = {};
        socklen_t clientLength = sizeof(client);
        const int received = recvfrom(sock, packet, MAX_QUERY_SIZE, 0, (struct sockaddr *)&client, &clientLength);
        if (received <= 0) {
            continue;
        }
        const size_t responseLength = buildResponse(packet, (size_t)received);
        if (responseLength > 0) {
            sendto(sock, packet, responseLength, 0, (struct sockaddr *)&client, clientLength);
        }
    }
}

bool CaptiveDns::start(uint32_t ipAddress)
{
    static bool started = false;
    if (started) {
        return true;
    }
    apAddress = ipAddress;
    started = xTaskCreate(dnsTask, "captive_dns", 4096, NULL, 5, NULL) == pdPASS;
    return started;
}
