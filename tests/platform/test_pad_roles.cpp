#include "net/copilot.h"
#include "platform/copilot_args.h"
#include "platform/input_shaping.h"
#include "platform/pad_roles.h"

#include <doctest/doctest.h>

#include <array>
#include <string>
#include <vector>

using namespace rally::platform;
using Mode = PadPick::Mode;

namespace {

// Dos mandos Xbox: XInput da su hueco en la ruta; los id son de cada proceso.
const PadCandidate kXboxA{11, "XInput#0"};
const PadCandidate kXboxB{12, "XInput#1"};
const PadCandidate kXboxC{13, "XInput#2"};

PadPick pick(std::vector<PadCandidate> pads, PadRole role, bool two_roles, int manual = 0) {
    return pick_pad(pads.data(), static_cast<int>(pads.size()), role, two_roles, manual);
}

bool parse(std::vector<const char*> args, CopilotArgs& out, std::string& error) {
    args.insert(args.begin(), "rally.exe");
    return parse_copilot_args(static_cast<int>(args.size()), const_cast<char**>(args.data()), out,
                              error);
}

} // namespace

TEST_CASE("pad roles: order is by path, then id, and does not depend on the list order") {
    // El orden de SDL, invertido: el mismo reparto.
    std::array<PadCandidate, 2> a{kXboxA, kXboxB};
    std::array<PadCandidate, 2> b{kXboxB, kXboxA};
    int order_a[2];
    int order_b[2];
    CHECK(order_pads(a.data(), 2, order_a) == 2);
    CHECK(order_pads(b.data(), 2, order_b) == 2);
    CHECK(a[static_cast<std::size_t>(order_a[0])].id == 11);
    CHECK(b[static_cast<std::size_t>(order_b[0])].id == 11);
    CHECK(b[static_cast<std::size_t>(order_b[1])].id == 12);
}

TEST_CASE("pad roles: no pads") {
    CHECK(pick({}, PadRole::Driver, false).mode == Mode::All); // un papel: como siempre
    CHECK(pick({}, PadRole::Driver, true).mode == Mode::None);
    CHECK(pick({}, PadRole::Copilot, true).mode == Mode::None);
    CHECK(pick({}, PadRole::Driver, false, 1).mode == Mode::None);
}

TEST_CASE("pad roles: one pad is the driver's and the copilot does not read it") {
    const PadPick driver = pick({kXboxA}, PadRole::Driver, true);
    CHECK(driver.mode == Mode::One);
    CHECK(driver.index == 0);
    CHECK(driver.position == 1);
    CHECK(pick({kXboxA}, PadRole::Copilot, true).mode == Mode::None);
}

TEST_CASE("pad roles: two pads, driver first and copilot second, whatever SDL's order") {
    for (const bool inverted : {false, true}) {
        std::vector<PadCandidate> pads = inverted ? std::vector<PadCandidate>{kXboxB, kXboxA}
                                                  : std::vector<PadCandidate>{kXboxA, kXboxB};
        const PadPick driver = pick(pads, PadRole::Driver, true);
        const PadPick copilot = pick(pads, PadRole::Copilot, true);
        REQUIRE(driver.mode == Mode::One);
        REQUIRE(copilot.mode == Mode::One);
        CHECK(pads[static_cast<std::size_t>(driver.index)].id == 11);
        CHECK(driver.position == 1);
        CHECK(pads[static_cast<std::size_t>(copilot.index)].id == 12);
        CHECK(copilot.position == 2);
    }
}

TEST_CASE("pad roles: the third pad and the following are not used") {
    const std::vector<PadCandidate> pads{kXboxC, kXboxA, kXboxB};
    CHECK(pads[static_cast<std::size_t>(pick(pads, PadRole::Driver, true).index)].id == 11);
    CHECK(pads[static_cast<std::size_t>(pick(pads, PadRole::Copilot, true).index)].id == 12);
}

TEST_CASE("pad roles: the driver's pad comes back with another id and keeps its role") {
    // Se desconecta el mando del conductor y vuelve con un id mayor, por el mismo hueco.
    const PadCandidate back{99, "XInput#0"};
    const std::vector<PadCandidate> pads{kXboxB, back};
    const PadPick driver = pick(pads, PadRole::Driver, true);
    CHECK(pads[static_cast<std::size_t>(driver.index)].id == 99);
    CHECK(driver.position == 1);
    CHECK(pads[static_cast<std::size_t>(pick(pads, PadRole::Copilot, true).index)].id == 12);
}

TEST_CASE("pad roles: while the driver's pad is gone the other one drives (transitory)") {
    const std::vector<PadCandidate> only_b{kXboxB};
    const PadPick driver = pick(only_b, PadRole::Driver, true);
    CHECK(driver.mode == Mode::One);
    CHECK(only_b[static_cast<std::size_t>(driver.index)].id == 12);
    CHECK(pick(only_b, PadRole::Copilot, true).mode == Mode::None);
}

TEST_CASE("pad roles: the copilot's pad is lost, the driver's does not change") {
    const std::vector<PadCandidate> both{kXboxA, kXboxB};
    const std::vector<PadCandidate> only_a{kXboxA};
    CHECK(pick(both, PadRole::Driver, true).position == 1);
    CHECK(pick(only_a, PadRole::Driver, true).position == 1);
    CHECK(pick(only_a, PadRole::Copilot, true).mode == Mode::None);
}

TEST_CASE("pad roles: the second pad arrives while the first is in use") {
    // Sin estado: con el segundo por una ruta mayor, el primero sigue siendo el conductor.
    const std::vector<PadCandidate> alone{kXboxA};
    const std::vector<PadCandidate> both{kXboxA, kXboxB};
    CHECK(alone[static_cast<std::size_t>(pick(alone, PadRole::Driver, true).index)].id == 11);
    CHECK(both[static_cast<std::size_t>(pick(both, PadRole::Driver, true).index)].id == 11);
    CHECK(both[static_cast<std::size_t>(pick(both, PadRole::Copilot, true).index)].id == 12);
}

TEST_CASE("pad roles: --mando picks the position, in range and out of range") {
    const std::vector<PadCandidate> pads{kXboxB, kXboxA, kXboxC};
    // El copiloto con --mando 1 y el conductor con --mando 2: los mandos intercambiados.
    const PadPick copilot = pick(pads, PadRole::Copilot, true, 1);
    const PadPick driver = pick(pads, PadRole::Driver, true, 2);
    CHECK(pads[static_cast<std::size_t>(copilot.index)].id == 11);
    CHECK(copilot.position == 1);
    CHECK(pads[static_cast<std::size_t>(driver.index)].id == 12);
    CHECK(driver.position == 2);
    // Fuera de rango: ninguno hasta que llegue.
    CHECK(pick(pads, PadRole::Driver, true, 4).mode == Mode::None);
    // Con un solo papel, --mando también elige (y sin él, todos).
    CHECK(pick(pads, PadRole::Driver, false, 3).mode == Mode::One);
    CHECK(pads[static_cast<std::size_t>(pick(pads, PadRole::Driver, false, 3).index)].id == 13);
    CHECK(pick(pads, PadRole::Driver, false).mode == Mode::All);
}

TEST_CASE("pad roles: a pad without path goes last, and several by id") {
    const PadCandidate no_path_low{5, ""};
    const PadCandidate no_path_high{50, ""};
    const std::vector<PadCandidate> pads{no_path_high, kXboxA, no_path_low};
    const PadPick first = pick(pads, PadRole::Driver, true);
    CHECK(pads[static_cast<std::size_t>(first.index)].id == 11);
    const PadPick second = pick(pads, PadRole::Copilot, true);
    CHECK(pads[static_cast<std::size_t>(second.index)].id == 5);
    const std::vector<PadCandidate> two{no_path_high, no_path_low};
    CHECK(two[static_cast<std::size_t>(pick(two, PadRole::Driver, true).index)].id == 5);
}

TEST_CASE("pad roles: the driver without a copilot uses every pad, last used wins") {
    // Un papel: el tracker decide por el último usado (dos mandos, el que se mueve).
    const std::vector<PadCandidate> pads{kXboxA, kXboxB};
    CHECK(pick(pads, PadRole::Driver, two_roles_driver(false, true)).mode == Mode::All);
    CHECK(pick(pads, PadRole::Driver, two_roles_driver(true, true)).mode == Mode::One);
    CHECK(pick(pads, PadRole::Copilot, false).mode == Mode::All);
}

TEST_CASE("pad roles: the pad of a role does not depend on the window focus with two roles") {
    // Criterio 2: de quién es el evento.
    CHECK(pad_counts(true, true));
    CHECK(pad_counts(true, false));
    // Un solo papel: igual que hoy, solo con el foco.
    CHECK(pad_counts(false, true));
    CHECK_FALSE(pad_counts(false, false));
}

TEST_CASE("pad roles: two roles only with the other role connected and in this PC") {
    // Conductor: el copiloto conectado y local (Host::copilot_local).
    CHECK(two_roles_driver(true, true));
    CHECK_FALSE(two_roles_driver(true, false)); // --abierto con un copiloto remoto
    CHECK_FALSE(two_roles_driver(false, true));
    CHECK_FALSE(two_roles_driver(false, false));
    // Copiloto: connect correcto y servidor local (Copilot::server_local tras connect).
    CHECK(two_roles_copilot(true, true));
    CHECK_FALSE(two_roles_copilot(true, false));
    CHECK_FALSE(two_roles_copilot(false, true)); // connect fallido: un solo papel
    CHECK_FALSE(two_roles_copilot(false, false));
}

TEST_CASE(
    "pad roles: localhost counts as local and a simulated network does not change the split") {
    // Con un net::Copilot de verdad por 127.0.0.1 (solo bucle local, sin DNS ni aviso del
    // cortafuegos): connect, server_local y, con la red simulada encendida, el mismo reparto.
    for (const char* address : {"127.0.0.1", "localhost"}) {
        rally::net::Copilot copilot;
        std::string error;
        const bool ok = copilot.connect(address, rally::net::kDefaultPort + 1, error);
        INFO(address, ": ", error);
        REQUIRE(ok);
        CHECK(two_roles_copilot(ok, copilot.server_local()));
        copilot.set_impairment(rally::net::Impairment{0.100, 0.030, 0.05}, 1);
        for (int i = 0; i < 10; ++i) {
            copilot.service(i / 60.0);
        }
        CHECK(two_roles_copilot(ok, copilot.server_local()));
    }
    // Sin host el estado no es «conectado», pero el reparto se decide con el resultado de connect.
}

TEST_CASE("pad roles: the filter in front of the tracker only passes the pad of the role") {
    // Dos mandos con lecturas distintas; el del copiloto (posición 2) está a fondo y el del
    // conductor en reposo. Lo que PadTracker ve es lo que deja pasar pick_includes.
    const std::vector<PadCandidate> pads{kXboxB, kXboxA};
    PadReading readings[2];
    readings[0].id = 12;
    readings[0].right_trigger = 1.0f; // el del copiloto
    readings[1].id = 11;              // el del conductor, en reposo
    const auto through = [&](PadRole role, bool two_roles, PadTracker& tracker) {
        const PadPick pick_for = pick(pads, role, two_roles);
        PadReading given[2];
        int count = 0;
        for (int i = 0; i < 2; ++i) {
            if (pick_includes(pick_for, i)) {
                given[count++] = readings[i];
            }
        }
        return tracker.update(given, count);
    };
    PadTracker driver;
    CHECK_FALSE(through(PadRole::Driver, true, driver).active); // no ve el acelerador del otro
    CHECK(driver.active_id() == 0);
    PadTracker copilot;
    const PadState copilot_state = through(PadRole::Copilot, true, copilot);
    CHECK(copilot_state.active);
    CHECK(copilot.active_id() == 12);
    CHECK(copilot_state.throttle == 1.0f);
    // Un solo papel: los ve todos y manda el último usado.
    PadTracker single;
    CHECK(through(PadRole::Driver, false, single).active);
    CHECK(single.active_id() == 12);
    // Y los dos índices pasan, no solo el primero: se mueve el del índice 1.
    const PadPick all = pick(pads, PadRole::Driver, false);
    CHECK(pick_includes(all, 0));
    CHECK(pick_includes(all, 1));
    PadReading later[2];
    later[0].id = 12; // en reposo
    later[1].id = 11;
    later[1].right_trigger = 1.0f;
    PadReading given_all[2];
    int given_count = 0;
    for (int i = 0; i < 2; ++i) {
        if (pick_includes(all, i)) {
            given_all[given_count++] = later[i];
        }
    }
    PadTracker single_late;
    CHECK(single_late.update(given_all, given_count).active);
    CHECK(single_late.active_id() == 11);
    // Sin elegido (--mando fuera de rango): ninguno.
    const PadPick out = pick(pads, PadRole::Driver, true, 5);
    CHECK_FALSE(pick_includes(out, 0));
    CHECK_FALSE(pick_includes(out, 1));
}

TEST_CASE("pad roles: --mando argument") {
    CopilotArgs args;
    std::string error;
    REQUIRE(parse({}, args, error));
    CHECK(args.pad == 0);
    REQUIRE(parse({"--mando", "2"}, args, error));
    CHECK(args.pad == 2);
    CHECK_FALSE(args.enabled);
    REQUIRE(parse({"--copiloto", "--mando", "1"}, args, error));
    CHECK(args.pad == 1);
    CHECK(args.enabled);
    REQUIRE(parse({"--mando", "3", "--copiloto", "127.0.0.1:29471"}, args, error));
    CHECK(args.pad == 3);
    CHECK(args.port == 29471);
    REQUIRE(
        parse({"--copiloto", "127.0.0.1", "--mando", "2", "--ventana", "1280x720"}, args, error));
    CHECK(args.pad == 2);
    CHECK(args.width == 1280);
    for (const char* bad : {"0", "-1", "abc", "2x", "", "1.5", "--copiloto"}) {
        CAPTURE(bad);
        CHECK_FALSE(parse({"--mando", bad}, args, error));
        CHECK_FALSE(error.empty());
    }
    CHECK_FALSE(parse({"--mando"}, args, error));
    CHECK_FALSE(parse({"--mando", "1", "--mando", "2"}, args, error));
}

TEST_CASE("pad roles: assignment news") {
    const PadPick one{Mode::One, 0, 1};
    const PadPick none{Mode::None, -1, 0};
    const PadPick all{Mode::All, -1, 0};
    CHECK(assignment_news(0, one, 11));  // llega el mando
    CHECK(assignment_news(11, none, 0)); // se pierde con dos papeles: «sin mando asignado»
    CHECK(assignment_news(11, one, 99)); // pasa a ser otro
    CHECK_FALSE(assignment_news(11, one, 11));
    CHECK_FALSE(assignment_news(0, none, 0)); // sigue sin haberlo
    CHECK_FALSE(assignment_news(11, all, 0)); // vuelta a un solo papel: sin noticia
    CHECK_FALSE(assignment_news(0, all, 0));  // en All, el último usado cambia: sin noticia
}

TEST_CASE("pad roles: XInput goes before HID, and a pad with a lower path takes position 1") {
    const PadCandidate ps{7, "\\\\?\\HID#VID_054C&PID_09CC"};
    // Xbox y PlayStation: conduce el Xbox, llegue antes o después.
    const std::vector<PadCandidate> both{ps, kXboxA};
    CHECK(both[static_cast<std::size_t>(pick(both, PadRole::Driver, true).index)].id == 11);
    // Llega un segundo mando con ruta menor: pasa a ser la posición 1 (el régimen sin estado).
    const std::vector<PadCandidate> before{kXboxB};
    const std::vector<PadCandidate> after{kXboxB, kXboxA};
    CHECK(before[static_cast<std::size_t>(pick(before, PadRole::Driver, true).index)].id == 12);
    CHECK(after[static_cast<std::size_t>(pick(after, PadRole::Driver, true).index)].id == 11);
}
