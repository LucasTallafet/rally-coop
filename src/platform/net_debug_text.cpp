#include "platform/net_debug_text.h"

#include <cstdio>

namespace rally::platform {

std::string host_listen_line(std::uint16_t port) {
    return "red: escucha en todas las interfaces, puerto " + std::to_string(port);
}

std::string host_link_line(bool local, std::uint64_t sent) {
    return std::string("red: copiloto ") + (local ? "local" : "remoto") + "   estados enviados " +
           std::to_string(sent);
}

std::string host_rtt_line(double rtt_ms, double variance_ms) {
    char buffer[64];
    std::snprintf(buffer, sizeof buffer, "red: RTT %.1f ms (variación %.1f ms)", rtt_ms,
                  variance_ms);
    return buffer;
}

} // namespace rally::platform
