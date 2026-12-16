#ifndef A2B_MAIN_SERVER_DISCOVERY_HPP
#define A2B_MAIN_SERVER_DISCOVERY_HPP

#include <cstddef>
namespace ServerDiscovery {
bool init();
bool find(char* uri, std::size_t uriSize, char* address, std::size_t addressSize);
}
#endif
