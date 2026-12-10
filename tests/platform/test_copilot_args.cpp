// --copiloto con IP o nombre y --abierto (lote 10, red-casas-plataforma). Sin ventana, sin DNS
// (nada resuelve un nombre) y sin abrir ningún host con open = true.

#include "net/address.h"
#include "net/host.h"
#include "platform/copilot_args.h"

#include <doctest/doctest.h>

#include <string>
#include <vector>

using namespace rally::platform;

namespace {

bool parse(std::vector<const char*> args, CopilotArgs& out, std::string& error) {
    args.insert(args.begin(), "rally.exe");
    return parse_copilot_args(static_cast<int>(args.size()), const_cast<char**>(args.data()), out,
                              error);
}

} // namespace

TEST_CASE("copilot args: criterion 1, an IP or a name with an optional port") {
    struct Good {
        const char* text;
        const char* address;
        int port;
    };
    const Good good[] = {
        {"100.101.102.103", "100.101.102.103", 29470},
        {"100.101.102.103:7777", "100.101.102.103", 7777},
        {"pc-lucas", "pc-lucas", 29470},
        {"pc-lucas.tail1234.ts.net:7777", "pc-lucas.tail1234.ts.net", 7777},
        {"localhost", "localhost", 29470},
        {"PC-Lucas", "PC-Lucas", 29470},
        {"a", "a", 29470},
    };
    for (const Good& g : good) {
        INFO(g.text);
        CopilotArgs out;
        std::string error;
        REQUIRE(parse({"--copiloto", g.text}, out, error));
        CHECK(error.empty());
        CHECK(out.enabled);
        CHECK(out.address == g.address);
        CHECK(out.port == g.port);
    }
}

TEST_CASE("copilot args: malformed addresses are rejected with a message and change nothing") {
    const std::string long_label(64, 'a');
    const std::string long_name = std::string(60, 'a') + "." + std::string(60, 'b') + "." +
                                  std::string(60, 'c') + "." + std::string(60, 'd') + "." +
                                  std::string(20, 'e'); // más de 253
    const std::vector<std::string> bad = {
        "",
        ":7777",
        "pc-lucas:",
        "pc-lucas:0",
        "pc-lucas:70000",
        "pc-lucas:77x7",
        "pc lucas",
        "-pc",
        "pc-",
        "pc-.net",
        "a..b",
        "pc-lucas.",
        // Textos que gethostbyname de Windows leería como una IP abreviada.
        "1.2.3",
        "1.2.3.256",
        "1234",
        "100.101.102",
        "1.2.3.4.5",
        "::1",
        "[::1]",
        "pc_lucas",
        "pc/lucas",
        "pc-lucas:1:2",
        long_label,
        long_name,
    };
    for (const std::string& text : bad) {
        INFO("«", text, "»");
        CopilotArgs out;
        std::string error;
        CHECK_FALSE(parse({"--copiloto", text.c_str()}, out, error));
        CHECK_FALSE(error.empty());
        // La dirección y el puerto que se devuelven no cambian con un texto que falla.
        std::string address = "antes";
        std::uint16_t port = 1234;
        std::string message;
        CHECK_FALSE(parse_host_port(text, address, port, message));
        CHECK(address == "antes");
        CHECK(port == 1234);
        CHECK_FALSE(message.empty());
    }
    // El límite: 63 caracteres en una etiqueta valen.
    CopilotArgs out;
    std::string error;
    const std::string edge(63, 'a');
    CHECK(parse({"--copiloto", edge.c_str()}, out, error));
}

TEST_CASE("copilot args: the port rules are the same as before") {
    CopilotArgs out;
    std::string error;
    CHECK(parse({"--copiloto"}, out, error));
    CHECK(out.address == "127.0.0.1");
    CHECK(out.port == 29470);
    CHECK_FALSE(parse({"--copiloto", "10.0.0.5:65536"}, out, error));
    CHECK(error.find("puerto") != std::string::npos);
    CHECK_FALSE(parse({"--copiloto", "10.0.0.256"}, out, error));
    CHECK(error.find("dirección") != std::string::npos);
}

TEST_CASE("copilot args: criterion 2, --abierto is read and the default host listens on loopback") {
    CopilotArgs out;
    std::string error;
    CHECK(parse({}, out, error));
    CHECK_FALSE(out.open);
    CHECK(parse({"--abierto"}, out, error));
    CHECK(out.open);
    CHECK_FALSE(out.enabled);
    CHECK(parse({"--tramo", "x.stage", "--abierto"}, out, error));
    CHECK(out.open);
    // Con --copiloto es un error con su mensaje, en cualquier orden.
    CHECK_FALSE(parse({"--copiloto", "--abierto"}, out, error));
    CHECK(error.find("--abierto") != std::string::npos);
    CHECK_FALSE(parse({"--abierto", "--copiloto", "10.0.0.5"}, out, error));
    CHECK_FALSE(parse({"--abierto", "--abierto"}, out, error));
    CHECK(error.find("repetido") != std::string::npos);
    // Sin --abierto, el host escucha solo en 127.0.0.1. Nunca se arranca uno abierto aquí (el
    // aviso del cortafuegos saldría por cada .exe de test): este solo escucha en bucle local.
    CHECK(rally::net::listen_address(false) == rally::net::kLoopback);
    rally::net::Host host;
    std::string host_error;
    REQUIRE(host.start(0, host_error));
    CHECK(host.listen_address() == rally::net::kLoopback);
}
