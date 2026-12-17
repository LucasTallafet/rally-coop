#include "platform/demo_driver_feel.h"

#include "platform/audio_snapshot.h"
#include "platform/cockpit_draw.h"
#include "platform/demo_common.h"
#include "platform/demo_driver_feel_keys.h"
#include "platform/fixed_step_clock.h"
#include "platform/gamepad.h"
#include "platform/input_shaping.h"
#include "platform/keys_raylib.h"
#include "platform/panel_geometry.h"

#include <optional>
#include <string>

namespace rally::platform {

using namespace demo;

DemoDriverFeel::DemoDriverFeel(DemoContext& ctx) {
    if (ctx.golden != nullptr) {
        return;
    }
    audio_ = std::make_unique<AudioOutput>();
    audio_->set_volume(static_cast<float>(ctx.settings.volume_pct) / 100.0f);
    ctx.audio = audio_.get();
    if (!audio_->ready()) {
        ctx.overlay.set_message(Overlay::Message::Settings, "audio: no hay dispositivo, sin sonido",
                                kError, kSettingsMessageNs);
    }
}

void DemoDriverFeel::handle_keys(DemoContext& ctx, FramePacer& /*pacer*/, PerfCounter& /*perf*/) {
    if (action_pressed(action(DriverFeelAction::Volume), ctx.frame_key_context) && audio_) {
        ctx.settings.volume_pct = next_volume_pct(ctx.settings.volume_pct);
        ctx.settings_saver.changed(now_ns());
        audio_->set_volume(static_cast<float>(ctx.settings.volume_pct) / 100.0f);
        ctx.overlay.set_message(Overlay::Message::Settings,
                                "F4: volumen " + std::to_string(ctx.settings.volume_pct) + " %",
                                kText, kShortMessageNs);
    }
    if (action_pressed(action(DriverFeelAction::SkidSound), ctx.frame_key_context) && audio_) {
        // A/B de lote 3: no se guarda ni va en la grabación; empieza siempre en el nuevo.
        const SkidModel next =
            audio_->skid_model() == SkidModel::New ? SkidModel::Legacy27 : SkidModel::New;
        audio_->set_skid_model(next);
        ctx.overlay.set_message(Overlay::Message::Settings,
                                next == SkidModel::New ? "6: deslizamiento nuevo"
                                                       : "6: deslizamiento de la 2.7",
                                kText, kShortMessageNs);
    }
}

void DemoDriverFeel::on_world_rebuilt(DemoContext& ctx) {
    // Todo a cero con el mundo nuevo (sin soplido ni golpe falso).
    feedback_.rebuild(ctx.car);
    cockpit_ = build_cockpit(ctx.car);
    previous_steer_ = 0.0f;
    current_steer_ = 0.0f;
    neutral_blink_.reset();
    panel_.reset(); // los contadores de pitidos vuelven a 0 con la generación nueva del audio
    ++audio_generation_;
    rebuilt_ = true;
}

void DemoDriverFeel::after_step(DemoContext& ctx) {
    // Con la telemetría y la orientación de este paso.
    const sim::CarTelemetry& telemetry = ctx.world->telemetry();
    previous_steer_ = current_steer_;
    current_steer_ = telemetry.steer;
    feedback_.step(telemetry, ctx.poses.current_car.rotation);
}

void DemoDriverFeel::after_steps(DemoContext& ctx, Gamepads& pads, float frame_impact,
                                 std::int64_t frame_ns) {
    // En pausa y al reconstruir el mundo, la vibración se para.
    const RumbleInput rumble_input = feedback_.take_frame(ctx.mode.blind);
    const Rumble continuous = continuous_rumble(rumble_input, ctx.mode.blind);
    if (const std::optional<Rumble> rumble =
            rumble_mixer_.update(continuous, frame_impact, frame_ns, ctx.paused || rebuilt_)) {
        pads.rumble(*rumble);
    }
    // El panel de notas (solo lee la cola del host y la `s` del coche): qué se ve y qué suena.
    const sim::StageRunState* run = ctx.world->stage_run();
    if (ctx.note_queue != nullptr && run != nullptr) {
        panel_.update(*ctx.note_queue, run->s, frame_ns);
    }
    if (audio_ && audio_->ready()) {
        AudioSnapshot snapshot;
        feedback_.fill(snapshot);
        snapshot.note_beeps_left = panel_.sounds().beeps_left;
        snapshot.note_beeps_right = panel_.sounds().beeps_right;
        snapshot.note_hazard_beeps = panel_.sounds().hazard_beeps;
        snapshot.note_erase_beeps = panel_.sounds().erase_beeps;
        snapshot.mark_beeps = ctx.mark_beeps;
        snapshot.generation = audio_generation_;
        snapshot.paused = ctx.paused;
        snapshot.blind = ctx.mode.blind;
        audio_->publish(snapshot);
    }
    rebuilt_ = false;
}

void DemoDriverFeel::begin_frame(DemoContext& ctx, const DemoFrame& frame) {
    if (frame.frame_impact > kImpactThreshold) {
        ctx.last_rumble_impact = frame.frame_impact;
    }
    // La cabeza (F9), interpolada con el mismo alpha que la pose del coche (demo_camera).
    ctx.head.reset();
    // Más la sacudida del ojo (camara-sacudida): no a ciegas ni con --golden.
    const double alpha = ctx.blend ? frame.steps.alpha : 1.0;
    ctx.head = eye_offset(ctx.settings.head_motion, ctx.mode.blind, ctx.golden != nullptr,
                          feedback_.head().drawn(alpha), feedback_.shake().drawn(alpha));
}

void DemoDriverFeel::draw_3d(DemoContext& ctx, const DemoFrame& frame) {
    if (ctx.view != 0 || ctx.zone_bench) {
        return;
    }
    // Interior (tarea 2.7): lo fijo, el volante con la dirección aplicada interpolada y la
    // pantalla con la marcha, las rpm y la presión del último paso.
    const sim::CarData& car = ctx.car;
    cockpit_frame_ = cockpit_;
    const float steer = ctx.blend ? previous_steer_ + (current_steer_ - previous_steer_) *
                                                          static_cast<float>(frame.steps.alpha)
                                  : current_steer_;
    append_steering_wheel(cockpit_frame_, car, steering_wheel_angle(steer, car));
    const sim::CarTelemetry& t = ctx.world->telemetry();
    CockpitDisplay display;
    display.gear = t.gear;
    display.rpm_fraction = t.engine_omega / car.limiter_speed;
    display.red_fraction = car.upshift_full / car.limiter_speed;
    display.turbo = car.boost_max > 0.0f;
    display.boost_fraction = display.turbo ? t.boost / car.boost_max : 0.0f;
    // Aviso de la N con el coche en marcha y el gas pisado (con --golden, siempre encendida).
    display.gear_visible =
        ctx.golden != nullptr ||
        neutral_blink_.visible(neutral_warning(t.gear, t.speed, t.throttle, t.shifting), t.step,
                               ctx.paused);
    append_display(cockpit_frame_, car, display);
    // Panel de notas, a la izquierda del volante: solo en el tramo (donde hay cola de notas).
    if (ctx.mode.stage && ctx.note_queue != nullptr) {
        append_note_panel(cockpit_frame_, car, panel_.view());
    }
    draw_cockpit(cockpit_frame_, ctx.poses.drawn_car, ctx.frame_camera.origin);
}

} // namespace rally::platform
