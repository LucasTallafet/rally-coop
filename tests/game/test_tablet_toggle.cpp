// Conmutador de la tablet (tablet-copiloto): la función pura y su paridad con los eventos que
// hace hoy la orden de la tablet del copiloto (T o Norte). La tabla es propia (criterio 16): no
// lee data/game/actions.txt.

#include "game/actions.h"

#include <doctest/doctest.h>

#include <cstdint>
#include <vector>

using namespace rally::game;

namespace {

const char* const kText = R"(
action = guardar_tablet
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

# solo en el test: ocupa las dos manos del copiloto
action = copilot_busy
car = any
tablet_requires = any
tablet_result = unchanged
branch = copilot
hands = 2
position = any
prepare_ms = 100
execute_ms = 1000
collect_ms = 100
)";

const char* const kOnlyStow = R"(
action = guardar_tablet
car = any
tablet_requires = out
tablet_result = stowed
branch = copilot
hands = 2
position = copilot_seat
prepare_ms = 200
execute_ms = 400
collect_ms = 200
)";

constexpr std::uint8_t kGuardar = 0;
constexpr std::uint8_t kSacar = 1;
constexpr std::uint8_t kBusy = 2;

const ActionTable& table() {
    static const ActionTable t = [] {
        ActionParseResult r = parse_actions(kText);
        REQUIRE(r.ok);
        return std::move(r.table);
    }();
    return t;
}

void run_to(ActionMachine& m, std::int64_t step) {
    while (m.now() < step) {
        m.advance(CarState{true});
    }
}

ActionEvent event(std::int64_t step, EventKind kind, std::uint8_t action) {
    return {static_cast<std::uint64_t>(step), Player::Copilot, kind, action};
}

struct Outcome {
    Reject reject;
    std::uint32_t serial;
    std::int64_t start;
    std::int64_t end;
    std::int64_t lost;
    bool operator==(const Outcome&) const = default;
};
Outcome outcome(const ApplyResult& r) { return {r.reject, r.serial, r.start, r.end, r.lost_steps}; }

// Una orden de la tablet sobre una máquina: la función y el evento resultante en `now()`.
ApplyResult order(ActionMachine& m, const ActionTable& t) {
    const TabletToggle toggle = tablet_toggle(t, m.tablet_stowed(), m.progress(Player::Copilot));
    REQUIRE(toggle.valid);
    return m.apply(event(m.now(), toggle.kind, toggle.action));
}

} // namespace

TEST_CASE("tablet_toggle: asks to stow when the tablet is out and to take it when it is stowed") {
    const TabletToggle out = tablet_toggle(table(), false, ActionProgress{});
    REQUIRE(out.valid);
    CHECK(out.kind == EventKind::Request);
    CHECK(out.action == kGuardar);
    const TabletToggle stowed = tablet_toggle(table(), true, ActionProgress{});
    REQUIRE(stowed.valid);
    CHECK(stowed.kind == EventKind::Request);
    CHECK(stowed.action == kSacar);
}

TEST_CASE("tablet_toggle: an active tablet action is cancelled, whatever the phase") {
    for (const std::uint8_t action : {kGuardar, kSacar}) {
        for (const Phase phase : {Phase::Prepare, Phase::Execute, Phase::Collect}) {
            ActionProgress progress;
            progress.active = true;
            progress.action = action;
            progress.phase = phase;
            const TabletToggle t = tablet_toggle(table(), action == kSacar, progress);
            REQUIRE(t.valid);
            CHECK(t.kind == EventKind::Cancel);
            CHECK(t.action == action);
        }
    }
}

TEST_CASE("tablet_toggle: another copilot action active does not count as a tablet action") {
    ActionMachine m(table());
    run_to(m, 5);
    REQUIRE(m.apply(event(5, EventKind::Request, kBusy)).ok());
    const ActionProgress progress = m.progress(Player::Copilot);
    REQUIRE(progress.active);
    const TabletToggle t = tablet_toggle(table(), m.tablet_stowed(), progress);
    REQUIRE(t.valid);
    CHECK(t.kind == EventKind::Request);
    CHECK(t.action == kGuardar);
    // La máquina lo rechaza; el motivo es el de la misma petición escrita a mano.
    ActionMachine other(table());
    run_to(other, 5);
    REQUIRE(other.apply(event(5, EventKind::Request, kBusy)).ok());
    const ApplyResult by_hand = other.apply(event(5, EventKind::Request, kGuardar));
    const ApplyResult by_toggle = m.apply(event(5, t.kind, t.action));
    CHECK_FALSE(by_toggle.ok());
    CHECK(outcome(by_toggle) == outcome(by_hand));
}

TEST_CASE("tablet_toggle: a table without the needed action gives no event") {
    CHECK_FALSE(tablet_toggle(ActionTable{}, false, ActionProgress{}).valid);
    CHECK_FALSE(tablet_toggle(ActionTable{}, true, ActionProgress{}).valid);
    const ActionParseResult only = parse_actions(kOnlyStow);
    REQUIRE(only.ok);
    CHECK(tablet_toggle(only.table, false, ActionProgress{}).valid);
    CHECK_FALSE(tablet_toggle(only.table, true, ActionProgress{}).valid); // falta sacar_tablet
}

TEST_CASE("tablet_toggle: the timeline hash is the same by the order and by the local events") {
    // Por la orden: la función decide en cada paso. A mano: los eventos que produce esa orden (T o
    // Norte).
    struct Step {
        std::int64_t at;
        EventKind kind;
        std::uint8_t action;
    };
    const std::vector<Step> by_hand = {
        {10, EventKind::Request, kGuardar},  // guardar, y termina
        {300, EventKind::Request, kSacar},   // sacar
        {320, EventKind::Cancel, kSacar},    // cancelada en preparar
        {400, EventKind::Request, kSacar},   //
        {460, EventKind::Cancel, kSacar},    // cancelada en ejecutar
        {600, EventKind::Request, kSacar},   //
        {750, EventKind::Cancel, kSacar},    // cancelada en recoger
        {900, EventKind::Request, kGuardar}, // dos órdenes en el mismo paso...
        {900, EventKind::Cancel, kGuardar},  // ...la segunda cancela
    };
    ActionMachine a(table());
    ActionMachine b(table());
    std::vector<Outcome> got_a;
    std::vector<Outcome> got_b;
    std::int64_t last = -1;
    for (const Step& s : by_hand) {
        run_to(a, s.at);
        run_to(b, s.at);
        got_a.push_back(outcome(order(a, table())));
        got_b.push_back(outcome(b.apply(event(s.at, s.kind, s.action))));
        last = s.at;
    }
    run_to(a, last + 400);
    run_to(b, last + 400);
    REQUIRE(got_a.size() == by_hand.size());
    for (std::size_t i = 0; i < got_a.size(); ++i) {
        CHECK_MESSAGE(got_a[i] == got_b[i], "orden ", i);
        CHECK(got_a[i].reject == Reject::Ok);
    }
    CHECK(a.timeline_hash() == b.timeline_hash());
    CHECK(a.timeline_hash() != ActionMachine(table()).timeline_hash());
    // Los pasos perdidos de cada cancelación: preparar 0, ejecutar > 0, recoger 0, el mismo paso 0.
    CHECK(got_a[2].lost == 0);
    CHECK(got_a[4].lost > 0);
    CHECK(got_a[6].lost == 0);
    CHECK(got_a[8].lost == 0);
    CHECK(a.save() == b.save());
    // La última orden pidió guardar y la segunda la canceló: la tablet sigue fuera.
    CHECK_FALSE(a.tablet_stowed());
    CHECK(a.tablet_stowed() == b.tablet_stowed());
}
