#include "car_worlds.h"
#include "game/actions.h"
#include "io/recording.h"
#include "io/replay.h"
#include "net/copilot.h"
#include "net/host.h"
#include "net/tablet_wire.h"
#include "platform/action_driver.h"
#include "platform/tablet_host.h"
#include "platform/tablet_ring.h"
#include "sim/demo_world.h"
#include "sim/jolt_runtime.h"
#include "sim/sim_input.h"
#include "sim/sim_world.h"

#include <doctest/doctest.h>

#include <chrono>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <thread>

// La tablet en el host (lote 8, conexiones-tablet): las órdenes del copiloto pasan por
// tablet_toggle y ActionDriver::submit, una tras otra, y quedan en la grabación.

using namespace rally;
using rally::game::EventKind;
using rally::game::Reject;
using rally::platform::ActionDriver;

namespace {

// Como data/game/actions.txt: guardar_tablet = 0 y sacar_tablet = 1.
const std::string kText = R"(action = guardar_tablet
car = any
tablet_requires = out
tablet_result = stowed
branch = copilot
hands = 2
position = copilot_seat
prepare_ms = 200
execute_ms = 400
collect_ms = 200

action = sacar_tablet
car = any
tablet_requires = stowed
tablet_result = out
branch = copilot
hands = 2
position = copilot_seat
prepare_ms = 200
execute_ms = 400
collect_ms = 200
)";

struct Rig {
    explicit Rig(const std::string& text) {
        desc = sim::zone_world(sim::Surface::Gravel, tests::reference_car());
        world.build(desc);
        world.seal();
        driver.load(text);
        driver.start(world);
        io::RecordingHeader header;
        header.commit = "test";
        header.world = io::serialize_world(desc);
        header.car_text = tests::reference_car_text();
        header.zone_hash = world.zone_hash();
        header.actions_text = driver.text();
        recorder.begin(std::move(header), 64);
    }
    void step(int count) {
        for (int i = 0; i < count; ++i) {
            recorder.ensure_capacity(1);
            world.step(input);
            recorder.append(input);
            driver.advance(world);
        }
    }
    sim::WorldDesc desc;
    sim::SimWorld world;
    sim::SimInput input;
    io::Recorder recorder;
    ActionDriver driver;
    net::TabletState tablet;
};

template <typename Done>
bool pump_until(net::Host& host, net::Copilot& copilot, Done done) {
    const auto start = std::chrono::steady_clock::now();
    const auto now = [&] {
        return std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
    };
    while (now() < 5.0) {
        host.service();
        copilot.service(now());
        if (done()) {
            return true;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    return done();
}

} // namespace

TEST_CASE("tablet host: the copilot key sends a request, and a second press during it cancels") {
    const sim::JoltRuntime runtime;
    Rig rig(kText);
    net::Host host;
    std::string error;
    REQUIRE_MESSAGE(host.start(0, error), error);
    net::Copilot copilot;
    REQUIRE_MESSAGE(copilot.connect("127.0.0.1", host.port(), error), error);
    host.set_world("mundo", "coche", 1);
    std::optional<net::WorldInfo> info;
    REQUIRE(pump_until(host, copilot, [&] {
        if (!info) {
            info = copilot.take_world();
        }
        return info.has_value();
    }));

    rig.step(10);
    REQUIRE(copilot.send_tablet_order());
    platform::TabletApplied first;
    REQUIRE(pump_until(host, copilot, [&] {
        first = platform::apply_tablet_orders(host, rig.driver, &rig.recorder, rig.tablet);
        return first.count > 0;
    }));
    CHECK(first.valid);
    CHECK(first.kind == EventKind::Request);
    CHECK(first.result.ok());
    CHECK(rig.driver.copilot_progress().active);
    REQUIRE(pump_until(host, copilot, [&] {
        host.service();
        return copilot.tablet().orders == 1;
    }));
    CHECK(copilot.tablet().last_kind == EventKind::Request);
    CHECK(copilot.tablet().last_result == Reject::Ok);
    CHECK(copilot.tablet().active);

    rig.step(30);
    REQUIRE(copilot.send_tablet_order());
    platform::TabletApplied second;
    REQUIRE(pump_until(host, copilot, [&] {
        second = platform::apply_tablet_orders(host, rig.driver, &rig.recorder, rig.tablet);
        return second.count > 0;
    }));
    CHECK(second.kind == EventKind::Cancel);
    CHECK(second.result.ok());
    CHECK_FALSE(rig.driver.copilot_progress().active);
    REQUIRE(pump_until(host, copilot, [&] { return copilot.tablet().orders == 2; }));
    CHECK(copilot.tablet().last_kind == EventKind::Cancel);
    CHECK(copilot.tablet().last_result == Reject::Ok);
    CHECK_FALSE(copilot.tablet().active);

    // Las dos quedan en la grabación, en el paso que se iba a simular, y se repite con hash OK.
    rig.step(50);
    const std::uint64_t live_hash = rig.driver.timeline_hash();
    const io::Recording recording = rig.recorder.finish(
        rig.world.state_hash(), io::timed_steps(rig.world), io::road_result(rig.world), live_hash);
    REQUIRE(recording.events.size() == 2);
    CHECK(recording.events[0].step == 10);
    CHECK(recording.events[0].kind == EventKind::Request);
    CHECK(recording.events[1].step == 40);
    CHECK(recording.events[1].kind == EventKind::Cancel);
    const io::ParseResult parsed = io::parse(io::serialize(recording));
    REQUIRE_MESSAGE(parsed.ok, parsed.error);
    const io::ReplayResult replayed = io::replay(parsed.recording);
    CHECK_MESSAGE(replayed.hash_ok, replayed.problem);
    CHECK(replayed.actions_hash == live_hash);
}

TEST_CASE("tablet host: a real rejection of the host reaches the copilot with its reason") {
    const sim::JoltRuntime runtime;
    // Como kText, pero guardar_tablet pide el coche parado (el motivo del rechazo es CarMoving).
    std::string text = kText;
    const std::string from = "car = any";
    const std::size_t at = text.find(from);
    REQUIRE(at != std::string::npos);
    text.replace(at, from.size(), "car = stopped");
    Rig rig(text);
    rig.input.throttle = sim::kAxisMax;
    rig.step(600); // el coche ya va a más de 2 km/h
    REQUIRE(rig.world.car_velocity().vz != 0.0f);
    net::Host host;
    std::string error;
    REQUIRE_MESSAGE(host.start(0, error), error);
    net::Copilot copilot;
    REQUIRE_MESSAGE(copilot.connect("127.0.0.1", host.port(), error), error);
    host.set_world("mundo", "coche", 1);
    std::optional<net::WorldInfo> info;
    REQUIRE(pump_until(host, copilot, [&] {
        if (!info) {
            info = copilot.take_world();
        }
        return info.has_value();
    }));
    REQUIRE(copilot.send_tablet_order());
    platform::TabletApplied applied;
    REQUIRE(pump_until(host, copilot, [&] {
        applied = platform::apply_tablet_orders(host, rig.driver, &rig.recorder, rig.tablet);
        return applied.count > 0;
    }));
    CHECK(applied.valid);
    CHECK(applied.kind == EventKind::Request);
    CHECK_FALSE(applied.result.ok());
    CHECK(applied.result.reject == Reject::CarMoving);
    CHECK(rig.tablet.last_kind == EventKind::Request);
    CHECK(rig.tablet.last_result == Reject::CarMoving);
    CHECK_FALSE(rig.driver.copilot_progress().active);
    REQUIRE(pump_until(host, copilot, [&] { return copilot.tablet().orders == 1; }));
    CHECK(copilot.tablet().last_kind == EventKind::Request);
    CHECK(copilot.tablet().last_result == Reject::CarMoving);
    // El copiloto lo avisa: un estado de la misma generación con una orden más y su motivo.
    net::TabletState before = copilot.tablet();
    before.orders = 0;
    const platform::TabletNotice notice = platform::tablet_notice(before, copilot.tablet());
    CHECK(notice.news);
    CHECK(notice.result == Reject::CarMoving);
}

TEST_CASE("tablet host: several orders in one frame are each evaluated after the previous one") {
    const sim::JoltRuntime runtime;
    Rig rig(kText);
    rig.step(5);
    const platform::TabletApplied out =
        platform::apply_tablet_toggles(3, rig.driver, &rig.recorder, rig.tablet);
    CHECK(out.count == 3);
    REQUIRE(rig.recorder.recording().events.size() == 3);
    CHECK(rig.recorder.recording().events[0].kind == EventKind::Request);
    CHECK(rig.recorder.recording().events[1].kind == EventKind::Cancel);
    CHECK(rig.recorder.recording().events[2].kind == EventKind::Request);
    for (const game::ActionEvent& e : rig.recorder.recording().events) {
        CHECK(e.step == 5);
    }
    CHECK(rig.tablet.orders == 3);
    CHECK(rig.tablet.active);
    CHECK(rig.tablet.last_kind == EventKind::Request);
}

TEST_CASE("tablet host: without actions the order is noted as unknown and nothing is recorded") {
    const sim::JoltRuntime runtime;
    Rig rig(std::string{});
    const platform::TabletApplied out =
        platform::apply_tablet_toggles(1, rig.driver, &rig.recorder, rig.tablet);
    CHECK(out.count == 1);
    CHECK_FALSE(out.valid);
    CHECK(rig.recorder.recording().events.empty());
    CHECK(rig.tablet.orders == 1);
    CHECK(rig.tablet.last_kind == EventKind::Request);
    CHECK(rig.tablet.last_result == Reject::UnknownAction);
}

TEST_CASE("tablet host: a new world keeps the order counter and the copilot gives no notice") {
    const sim::JoltRuntime runtime;
    Rig rig(kText);
    net::Host host;
    std::string error;
    REQUIRE_MESSAGE(host.start(0, error), error);
    net::Copilot copilot;
    REQUIRE_MESSAGE(copilot.connect("127.0.0.1", host.port(), error), error);
    host.set_world("mundo", "coche", 1);
    std::optional<net::WorldInfo> info;
    REQUIRE(pump_until(host, copilot, [&] {
        if (!info) {
            info = copilot.take_world();
        }
        return info.has_value();
    }));
    // Dos órdenes en el mundo A (pedir y cancelar).
    REQUIRE(copilot.send_tablet_order());
    REQUIRE(copilot.send_tablet_order());
    int applied = 0;
    REQUIRE(pump_until(host, copilot, [&] {
        applied += platform::apply_tablet_orders(host, rig.driver, &rig.recorder, rig.tablet).count;
        return applied == 2;
    }));
    REQUIRE(pump_until(host, copilot, [&] { return copilot.tablet().orders == 2; }));
    const net::TabletState before = copilot.tablet();

    // Mundo nuevo: máquina nueva y otro envío del mundo; `tablet` no se reinicia.
    rig.driver.start(rig.world);
    host.set_world("mundo", "coche", 2);
    std::optional<net::WorldInfo> second;
    REQUIRE(pump_until(host, copilot, [&] {
        platform::apply_tablet_orders(host, rig.driver, &rig.recorder, rig.tablet);
        if (!second) {
            second = copilot.take_world();
        }
        return second.has_value() && copilot.tablet().orders == 2 &&
               copilot.tablet().generation == second->generation;
    }));
    CHECK(second->generation != info->generation);
    CHECK(copilot.tablet().orders == 2); // N, no 0
    CHECK_FALSE(copilot.tablet().active);
    CHECK_FALSE(copilot.tablet().stowed);
    // El primer estado de la generación nueva es la base: ningún aviso.
    CHECK_FALSE(platform::tablet_notice(net::TabletState{}, copilot.tablet()).news);
    CHECK_FALSE(platform::tablet_notice(before, copilot.tablet()).news);
}

TEST_CASE("tablet ring: hidden when stowed or active, and the fraction follows the host step") {
    net::TabletState state;
    CHECK_FALSE(platform::tablet_hidden(state));
    CHECK_FALSE(platform::tablet_ring(state, 100).visible);
    state.stowed = true;
    CHECK(platform::tablet_hidden(state));
    CHECK_FALSE(platform::tablet_ring(state, 100).visible); // guardada y quieta: sin anillo
    state = net::TabletState{};
    state.active = true;
    state.start = 100;
    state.end = 300;
    state.phase = game::Phase::Execute;
    CHECK(platform::tablet_hidden(state));
    const platform::TabletRing mid = platform::tablet_ring(state, 200);
    CHECK(mid.visible);
    CHECK(mid.fraction == doctest::Approx(0.5f));
    CHECK(mid.phase == game::Phase::Execute);
    CHECK(platform::tablet_ring(state, 50).fraction == 0.0f);
    CHECK(platform::tablet_ring(state, 100).fraction == 0.0f);
    CHECK(platform::tablet_ring(state, 999).fraction == 1.0f);
    // Antes de `start` no da la vuelta en u32.
    state.start = 4000000000u;
    state.end = 4000000200u;
    CHECK(platform::tablet_ring(state, 5).fraction == 0.0f);
}

TEST_CASE("tablet ring: the drawn step never runs more than the buffer in use past the newest") {
    // El adelanto es el búfer en uso (14, 24 o 36 pasos: 60, 100 y 150 ms), no un 24 fijo.
    CHECK(platform::tablet_ring_step(1000, 990, 24) == 1000);
    CHECK(platform::tablet_ring_step(5000, 990, 24) == 1014); // host en pausa: el reloj sigue
    CHECK(platform::tablet_ring_step(5000, 990, 14) == 1004);
    CHECK(platform::tablet_ring_step(5000, 990, 36) == 1026);
    CHECK(platform::tablet_ring_step(1020, 990, 14) == 1004); // más viejo que el búfer
    CHECK(platform::tablet_ring_step(1020, 990, 36) == 1020);
    net::TabletState state;
    state.active = true;
    state.start = 1000;
    state.end = 1200;
    const float paused =
        platform::tablet_ring(state, platform::tablet_ring_step(9999, 1100, 24)).fraction;
    CHECK(paused == doctest::Approx(124.0f / 200.0f));
}

TEST_CASE("tablet ring: the label is never empty") {
    net::TabletState state;
    state.stowed = true;
    CHECK_FALSE(platform::tablet_ring_label(state).empty());
    state.active = true;
    for (const game::Phase phase :
         {game::Phase::Waiting, game::Phase::Prepare, game::Phase::Execute, game::Phase::Collect,
          game::Phase::Done}) {
        state.phase = phase;
        state.stowed = true;
        const std::string sacando = platform::tablet_ring_label(state);
        state.stowed = false;
        const std::string guardando = platform::tablet_ring_label(state);
        CHECK(sacando.find("sacando") == 0);
        CHECK(guardando.find("guardando") == 0);
        // Sin fase (Waiting, Done) no queda un separador colgando.
        CHECK(sacando.size() >= 17);
        CHECK(sacando.back() != ' ');
    }
}

TEST_CASE("tablet notice: a rejected order gives a notice, a first state does not") {
    net::TabletState before;
    before.generation = 3;
    before.orders = 5;
    net::TabletState after = before;
    CHECK_FALSE(platform::tablet_notice(before, after).news); // sin cambios
    after.orders = 6;
    after.last_kind = EventKind::Request;
    after.last_result = Reject::UnknownAction;
    const platform::TabletNotice notice = platform::tablet_notice(before, after);
    CHECK(notice.news);
    CHECK(notice.result == Reject::UnknownAction);
    after.generation = 4; // mundo nuevo: base
    CHECK_FALSE(platform::tablet_notice(before, after).news);
    CHECK_FALSE(platform::tablet_notice(net::TabletState{}, after).news);
}
