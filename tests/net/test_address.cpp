// Direcciones, escucha y copiloto local o remoto (lote 10, red-casas). Ningún test abre un
// socket fuera de 127.0.0.1: atar un UDP a todas las interfaces hace que Windows saque el aviso del
// cortafuegos para cada .exe de test. Lo de «escuchar en todas las interfaces» se prueba como
// función pura (la elección); la conexión real es de la prueba de Lucas con --abierto.

#include "net/address.h"
#include "net/copilot.h"
#include "net/host.h"
#include "pump.h"

#include <doctest/doctest.h>

#include <string>

namespace {

using namespace rally::net;
using rally::tests::pump;

Ipv4 ip_of(const char* text) {
    Ipv4 ip;
    REQUIRE_MESSAGE(parse_ipv4(text, ip), text);
    return ip;
}

} // namespace

TEST_CASE("net_address: loopback is 127.0.0.0/8 and any other address is remote") {
    CHECK(is_loopback(ip_of("127.0.0.1")));
    CHECK(is_loopback(ip_of("127.1.2.3")));
    CHECK_FALSE(is_loopback(ip_of("100.101.102.103"))); // Tailscale
    CHECK_FALSE(is_loopback(ip_of("192.168.1.20")));
    CHECK_FALSE(is_loopback(ip_of("10.0.0.5")));
    CHECK_FALSE(is_loopback(ip_of("0.0.0.0")));
    CHECK_FALSE(is_loopback(ip_of("128.0.0.1")));
}

TEST_CASE("net_address: parsing is strict and round-trips") {
    for (const char* bad :
         {"", "127.0.0", "127.0.0.1.1", "256.0.0.1", "1.2.3.", ".1.2.3", "a.b.c.d", "1.2.3.4 ",
          " 1.2.3.4", "1..2.3", "0001.2.3.4", "pc-lucas", "-1.2.3.4", "localhost"}) {
        Ipv4 ip{{9, 9, 9, 9}};
        CHECK_FALSE(parse_ipv4(bad, ip));
        CHECK(ip == Ipv4{{9, 9, 9, 9}}); // no cambia
    }
    for (const char* good : {"0.0.0.0", "127.0.0.1", "100.101.102.103", "255.255.255.255"}) {
        CHECK(to_string(ip_of(good)) == good);
    }
    // Por el u32 de ENet: el primer octeto en el byte bajo.
    CHECK(enet_host_from_ipv4(ip_of("127.0.0.1")) == 0x0100007Fu);
    CHECK(ipv4_from_enet_host(0x0100007Fu) == ip_of("127.0.0.1"));
    CHECK(ipv4_from_enet_host(enet_host_from_ipv4(ip_of("100.101.102.103"))) ==
          ip_of("100.101.102.103"));
}

TEST_CASE("net_address: the host listens on 127.0.0.1 unless asked, the copilot binds by host") {
    CHECK(listen_address(false) == ip_of("127.0.0.1"));
    CHECK(listen_address(true) == ip_of("0.0.0.0"));
    CHECK(copilot_bind_address(ip_of("127.0.0.1")) == ip_of("127.0.0.1"));
    CHECK(copilot_bind_address(ip_of("127.9.9.9")) == ip_of("127.0.0.1"));
    CHECK(copilot_bind_address(ip_of("100.101.102.103")) == ip_of("0.0.0.0"));
    CHECK(copilot_bind_address(ip_of("192.168.1.20")) == ip_of("0.0.0.0"));
}

TEST_CASE("net_address: default host listens on 127.0.0.1 and a copilot connects by IP and name") {
    Host host;
    std::string error;
    REQUIRE_MESSAGE(host.start(0, error), error);
    CHECK(host.listen_address() == ip_of("127.0.0.1"));
    CHECK_FALSE(host.copilot_local()); // sin copiloto

    for (const char* name : {"127.0.0.1", "localhost"}) {
        Copilot copilot;
        REQUIRE_MESSAGE(copilot.connect(name, host.port(), error), error);
        CHECK(copilot.server_local());
        REQUIRE(pump(&host, {&copilot},
                     [&] { return host.copilot_connected() && copilot.stats().connected; }));
        CHECK(host.copilot_local());
        CHECK(copilot.buffer_info().server_local);
        CHECK(host.stats().rtt_variance_s >= 0.0);
    }
}

TEST_CASE("net_address: an address that is not valid is refused without touching the system") {
    Copilot copilot;
    std::string error;
    CHECK_FALSE(copilot.connect("", 29470, error));
    CHECK(error.find("no válida") != std::string::npos);
}
