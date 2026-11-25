#include "ServerDiscovery.hpp"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include "esp_log.h"
#include "esp_netif_ip_addr.h"
#include "mdns.h"

namespace {
constexpr char kLogTag[] = "discovery";
// Must match SERVICE_TYPE in ocr_service/discovery.py ("_a2b._tcp.local.").
constexpr char kServiceType[] = "_a2b";
constexpr char kProtocol[] = "_tcp";
constexpr char kDefaultPath[] = "/ws";
constexpr std::uint32_t kQueryTimeoutMs = 3000;
constexpr std::size_t kMaxResults = 4;
bool s_ready = false;

const char* txtValue(const mdns_result_t* result, const char* key) {
    for (std::size_t i = 0; i < result->txt_count; ++i) {
        if (std::strcmp(result->txt[i].key, key) == 0 && result->txt[i].value != nullptr)
            return result->txt[i].value;
    }
    return nullptr;
}

// First IPv4 address of a result; if the answer did not include it, the
// server's host name is resolved with a second query.
bool ipv4Of(const mdns_result_t* result, esp_ip4_addr_t& ip) {
    for (const mdns_ip_addr_t* a = result->addr; a != nullptr; a = a->next) {
        if (a->addr.type == ESP_IPADDR_TYPE_V4) {
            ip = a->addr.u_addr.ip4;
            return true;
        }
    }
    return result->hostname != nullptr && mdns_query_a(result->hostname, kQueryTimeoutMs, &ip) == ESP_OK;
}
}

namespace ServerDiscovery {

bool init() {
    esp_err_t err = mdns_init();
    if (err != ESP_OK) {
        ESP_LOGE(kLogTag, "mdns_init failed (%s)", esp_err_to_name(err));
        return false;
    }
    mdns_hostname_set("a2b");
    mdns_instance_name_set("Anything to Braille");
    s_ready = true;
    return true;
}

bool find(char* uri, std::size_t uriSize, char* address, std::size_t addressSize) {
    if (!s_ready)
        return false;
    mdns_result_t* results = nullptr;
    const esp_err_t err = mdns_query_ptr(kServiceType, kProtocol, kQueryTimeoutMs, kMaxResults, &results);
    if (err != ESP_OK || results == nullptr) {
        ESP_LOGW(kLogTag, "No se ha encontrado el servidor del PC por mDNS");
        return false;
    }

    bool found = false;
    for (const mdns_result_t* r = results; r != nullptr && !found; r = r->next) {
        esp_ip4_addr_t ip{};
        if (r->port == 0 || !ipv4Of(r, ip))
            continue;
        const char* path = txtValue(r, "path");
        if (path == nullptr || path[0] != '/')
            path = kDefaultPath;
        std::snprintf(address, addressSize, IPSTR ":%u", IP2STR(&ip), static_cast<unsigned>(r->port));
        std::snprintf(uri, uriSize, "ws://%s%s", address, path);
        ESP_LOGI(kLogTag, "Servidor encontrado: %s (%s)", uri, r->instance_name != nullptr ? r->instance_name : "?");
        found = true;
    }
    mdns_query_results_free(results);
    return found;
}

}
