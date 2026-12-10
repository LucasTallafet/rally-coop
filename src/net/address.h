#pragma once

// Direcciones IPv4 y quién escucha o se ata a dónde (lote 10, red-casas). Funciones puras: no
// leen nada del sistema, no resuelven nombres. Sin ENet. La clasificación «bucle local» es esta y
// solo esta: la plataforma y el host la usan sobre la IPv4 numérica.

#include <array>
#include <cstdint>
#include <string>
#include <string_view>

namespace rally::net {

struct Ipv4 {
    std::array<std::uint8_t, 4> octets{};
    friend bool operator==(const Ipv4&, const Ipv4&) = default;
};

inline constexpr Ipv4 kLoopback{{127, 0, 0, 1}};
inline constexpr Ipv4 kAnyAddress{{0, 0, 0, 0}};

// «a.b.c.d» con cuatro decimales de 0 a 255, sin espacios ni signos (hasta tres cifras cada
// uno). false si no cuadra; `out` no cambia.
bool parse_ipv4(std::string_view text, Ipv4& out);
std::string to_string(const Ipv4& address);

// 127.0.0.0/8. Una dirección del propio PC que no sea de ese bloque (LAN, Tailscale) es remota.
bool is_loopback(const Ipv4& address);

// Dónde escucha el host: 127.0.0.1 (sin aviso del cortafuegos) o, si se pide, todas las
// interfaces.
Ipv4 listen_address(bool open);
// A dónde se ata el copiloto: 127.0.0.1 si el host es de bucle local; si no, cualquiera.
Ipv4 copilot_bind_address(const Ipv4& host);

// El u32 que guarda ENetAddress::host: los octetos en el orden de la red, que en little-endian
// (el único destino, Windows) deja el primer octeto en el byte bajo.
Ipv4 ipv4_from_enet_host(std::uint32_t host);
std::uint32_t enet_host_from_ipv4(const Ipv4& address);

} // namespace rally::net
