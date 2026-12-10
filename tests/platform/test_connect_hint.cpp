// La pista de «no conecta» y el mensaje de connect fallido (lote 10). Puro: sin red ni DNS.

#include "platform/connect_hint.h"

#include <doctest/doctest.h>

#include <string>

using namespace rally::platform;

TEST_CASE("connect hint: nothing before 5 s or after having connected once") {
    CHECK(connect_hint({false, false, 0.0}).empty());
    CHECK(connect_hint({false, false, kConnectHintAfterS - 0.01}).empty());
    CHECK(connect_hint({true, false, kConnectHintAfterS - 0.01}).empty());
    // Ya conectó alguna vez: «sin conexión, reintentando» basta.
    CHECK(connect_hint({false, true, 60.0}).empty());
    CHECK(connect_hint({true, true, 60.0}).empty());
}

TEST_CASE("connect hint: remote says what to check, local does not talk about the firewall") {
    const std::string remote = connect_hint({false, false, kConnectHintAfterS});
    CHECK(remote.find("dirección") != std::string::npos);
    CHECK(remote.find("puerto") != std::string::npos);
    CHECK(remote.find("cortafuegos") != std::string::npos);
    CHECK(remote.find("--abierto") != std::string::npos);
    const std::string local = connect_hint({true, false, 30.0});
    CHECK_FALSE(local.empty());
    CHECK(local.find("cortafuegos") == std::string::npos);
    CHECK(local.find("--abierto") == std::string::npos);
    CHECK(local.find("juego que conduce") != std::string::npos);
}

TEST_CASE("connect hint: the failed connect message carries the network error as is") {
    const std::string name = connect_failed_message("pc-lucas", true, "no se resuelve");
    CHECK(name.find("«pc-lucas»") != std::string::npos);
    CHECK(name.find("no se resuelve") != std::string::npos);
    CHECK(name.find("Tailscale") != std::string::npos);
    CHECK(name.find("tailscale ip -4") != std::string::npos);
    CHECK(name.find("Cierra y vuelve a abrir") != std::string::npos);
    const std::string ip = connect_failed_message("10.0.0.5", false, "socket");
    CHECK(ip.find("socket") != std::string::npos);
    CHECK(ip.find("Tailscale") == std::string::npos);
}
