// Tarea fallos-prueba (lote 9): los ajustes «solo parado» con el coche en marcha en el modo
// tramo. Sin ventana: la regla es la misma que usa keys_raylib (key_press_outcome) y el guardián
// sale del mundo (make_key_gate), como en DriveDemo::handle_keys.

#include "car_worlds.h"
#include "platform/demo_world_keys.h"
#include "platform/demo_zone_modes_keys.h"
#include "platform/keys.h"
#include "platform/stage_mode.h"
#include "sim/jolt_runtime.h"
#include "sim/sim_world.h"
#include "stage_driver.h"

#include <doctest/doctest.h>

#include <string>
#include <vector>

using namespace rally;
using namespace rally::platform;

namespace {

// Las filas de la tabla que piden coche parado y valen en el modo tramo.
std::vector<ActionRef> stage_gated_actions() {
    std::vector<ActionRef> out;
    for (const KeyBinding& b : key_table()) {
        if (b.needs_stop && (b.contexts & kContextStage) != 0) {
            out.push_back(ActionRef{b.table, b.action});
        }
    }
    return out;
}

} // namespace

TEST_CASE("fallos-prueba: moving at 30 km/h in the stage, every stop-only key is blocked") {
    const sim::JoltRuntime runtime;
    StageSelection selection;
    std::string error;
    REQUIRE_MESSAGE(selection.set_text(tests::lazadas_stage_text(), error), error);
    sim::WorldDesc desc = stage_world_desc(selection, tests::reference_car(), {});
    desc.car_spawn.speed = 30.0f / 3.6f;
    sim::SimWorld world;
    world.build(desc);
    world.seal();
    REQUIRE(world.stage_run() != nullptr);

    // 1, 2, 3, F2, F5, F6, F8, K, U y Retroceso; M no vale en el tramo.
    const std::vector<ActionRef> gated = stage_gated_actions();
    CHECK(gated.size() == 11); // y 8 / 9, los perfiles de prueba (lote 10)
    // Toda fila con una de esas teclas que valga en el tramo lleva la marca: ninguna otra función
    // (otra fila) puede dejar pasar 1, 2, 3, F2, F5, F6, F8, K, U o Retroceso.
    const Key keys[] = {Key::One, Key::Two, Key::Three, Key::F2, Key::F5,
                        Key::F6,  Key::F8,  Key::K,     Key::U,  Key::Backspace};
    int seen = 0;
    for (const KeyBinding& b : key_table()) {
        if ((b.contexts & kContextStage) == 0) {
            continue;
        }
        for (const auto* chords : {&b.keys, &b.pair_keys}) {
            for (const KeyChord& c : *chords) {
                for (const Key k : keys) {
                    if (c.key == k && !c.alt) {
                        ++seen;
                        CHECK_MESSAGE(b.needs_stop, b.text);
                    }
                }
            }
        }
    }
    CHECK(seen == 10);
    CHECK_FALSE(action_valid_in(action(ZoneModeAction::BlindMode), kContextStage));

    for (int phase = 0; phase < 2; ++phase) {
        // Fase 0: justo tras construir; fase 1: tras 240 pasos sin acelerador.
        if (phase == 1) {
            for (int i = 0; i < sim::kStepsPerSecond; ++i) {
                world.step(sim::SimInput{});
            }
        }
        const KeyGate gate = make_key_gate(world, false);
        INFO("fase ", phase);
        CHECK_FALSE(gate.allowed);
        for (const ActionRef& a : gated) {
            CHECK(key_press_outcome(a, true, gate) == KeyPress::Blocked);
            CHECK(key_press_outcome(a, false, gate) == KeyPress::Idle);
        }
        // Las que no llevan la marca disparan en marcha.
        CHECK(key_press_outcome(action(WorldAction::SteerDevice), true, gate) == KeyPress::Fire);
        CHECK(key_press_outcome(action(WorldAction::SensitivityDown), true, gate) ==
              KeyPress::Fire);
        // En pausa valen todas.
        const KeyGate paused = make_key_gate(world, true);
        for (const ActionRef& a : gated) {
            CHECK(key_press_outcome(a, true, paused) == KeyPress::Fire);
        }
    }

    // Parado, valen.
    sim::SimWorld parked;
    parked.build(stage_world_desc(selection, tests::reference_car(), {}));
    parked.seal();
    const KeyGate stopped = make_key_gate(parked, false);
    CHECK(stopped.allowed);
    for (const ActionRef& a : gated) {
        CHECK(key_press_outcome(a, true, stopped) == KeyPress::Fire);
    }
}
