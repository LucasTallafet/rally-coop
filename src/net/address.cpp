#include "net/address.h"

namespace rally::net {

bool parse_ipv4(std::string_view text, Ipv4& out) {
    Ipv4 result;
    std::size_t pos = 0;
    for (std::size_t part = 0; part < 4; ++part) {
        std::size_t digits = 0;
        unsigned value = 0;
        while (pos < text.size() && text[pos] >= '0' && text[pos] <= '9') {
            value = value * 10 + static_cast<unsigned>(text[pos] - '0');
            ++pos;
            if (++digits > 3) {
                return false;
            }
        }
        if (digits == 0 || value > 255) {
            return false;
        }
        result.octets[part] = static_cast<std::uint8_t>(value);
        if (part < 3) {
            if (pos >= text.size() || text[pos] != '.') {
                return false;
            }
            ++pos;
        }
    }
    if (pos != text.size()) {
        return false;
    }
    out = result;
    return true;
}

std::string to_string(const Ipv4& address) {
    std::string s;
    for (std::size_t i = 0; i < 4; ++i) {
        if (i > 0) {
            s += '.';
        }
        s += std::to_string(static_cast<unsigned>(address.octets[i]));
    }
    return s;
}

bool is_loopback(const Ipv4& address) { return address.octets[0] == 127; }

Ipv4 listen_address(bool open) { return open ? kAnyAddress : kLoopback; }

Ipv4 copilot_bind_address(const Ipv4& host) { return is_loopback(host) ? kLoopback : kAnyAddress; }

Ipv4 ipv4_from_enet_host(std::uint32_t host) {
    Ipv4 a;
    for (std::size_t i = 0; i < 4; ++i) {
        a.octets[i] = static_cast<std::uint8_t>((host >> (8 * i)) & 0xFFu);
    }
    return a;
}

std::uint32_t enet_host_from_ipv4(const Ipv4& address) {
    std::uint32_t host = 0;
    for (std::size_t i = 0; i < 4; ++i) {
        host |= static_cast<std::uint32_t>(address.octets[i]) << (8 * i);
    }
    return host;
}

} // namespace rally::net
