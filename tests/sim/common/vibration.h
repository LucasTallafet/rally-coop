#pragma once

// Vibración vertical de la carrocería y pasadas por el tramo (tarea irregularidad-b, lote 8): el
// método del consultor (mensajes/lote-7-cierre-consultor.md §1; prompt de irregularidad-b,
// criterio 1) y las dos pasadas que lo miden, la del conductor de test y la guionizada a la
// velocidad de referencia. Lo usan test_stage_roughness.cpp y stage_measure.cpp (modo «irrb»).

#include "car_worlds.h"
#include "sim/sim_world.h"
#include "sim/stage_roughness.h"
#include "sim/stage_track.h"
#include "stage_driver.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

namespace rally::tests {

// Lo que se guarda de cada paso de una pasada.
struct PassSample {
    double s = 0.0;
    float ay = 0.0f;
    float impact = 0.0f;
    float speed = 0.0f;
    bool on_road = true;
    bool grounded = true; // las cuatro ruedas con contacto (contact = 1)
    int airborne = 0;     // ruedas sin contacto
    int unloaded = 0;     // ruedas sin contacto o con load ≤ 0 (revisión de la tarea, cambio 4)
    float max_compression = 0.0f;
    float bump_compression = 0.0f; // la mayor de las ruedas sobre un bache (0 si ninguna)
    std::int32_t resets = 0;
};

struct Pass {
    std::vector<PassSample> samples;
    sim::StageRunState run{};
    bool always_on_road = true;
};

// Una pasada por el tramo desde la salida parada hasta la meta (o `seconds`): con `reference`, la
// velocidad objetivo es `factor`·v_ref unos metros por delante (revisión de la tarea, cambio 6) y
// el conductor no limita por su cuenta en las curvas (`lateral` 100); sin él, el conductor de test
// a `speed` m/s con `lateral`. Se sigue `extra` m tras la meta (la recta en mal estado).
inline Pass drive_pass(const std::string& text, const sim::StageTrack& track, bool reference,
                       double speed, double lateral, double factor = 0.9, int seconds = 200,
                       double extra = 0.0) {
    sim::SimWorld world;
    sim::WorldDesc desc;
    desc.stage_text = text;
    desc.car = true;
    desc.car_data = reference_car();
    sim::CarSpawn spawn = sim::stage_spawn(track, 0.0, 0.0f);
    const sim::StagePose p = track.pose(0.0);
    spawn.x = p.x;
    spawn.z = p.z;
    spawn.y = p.y;
    spawn.yaw = static_cast<float>(-p.heading);
    desc.car_spawn = spawn;
    world.build(desc);
    world.seal();
    world.set_telemetry(true);
    const sim::ReferenceSpeedProfile ref = sim::ReferenceSpeedProfile::build(track.axis());
    StageDriver driver(track, reference ? 1.0 : speed, reference ? 100.0 : lateral);
    Pass out;
    const double end_s = track.axis().length() + extra;
    for (int i = 0; i < seconds * sim::kStepsPerSecond; ++i) {
        if (reference) {
            const sim::BodyVelocity v = world.car_velocity();
            const double ahead = 5.0 + 0.3 * std::hypot(v.vx, v.vz);
            driver.set_speed(factor * ref.speed(driver.s() + ahead));
        }
        world.step(driver.input(world.car_pose(), world.car_velocity()));
        const sim::StageRunState& run = *world.stage_run();
        const sim::CarTelemetry& t = world.telemetry();
        PassSample sample;
        sample.s = run.s;
        sample.ay = t.ay;
        sample.impact = t.impact;
        sample.speed = t.speed;
        sample.on_road = run.on_road;
        sample.resets = run.resets + run.shortcuts;
        const sim::BodyPose pose = world.car_pose();
        const double yaw = -car_heading(pose);
        for (int k = 0; k < sim::kWheelCount; ++k) {
            const sim::WheelTelemetry& w = t.wheels[static_cast<std::size_t>(k)];
            const bool lost = w.contact == 0 || w.load <= 0.0f;
            sample.unloaded += lost ? 1 : 0;
            sample.airborne += w.contact == 0 ? 1 : 0;
            sample.max_compression = std::max(sample.max_compression, w.compression);
            if (track.roughness().bumps().empty() || w.contact == 0) {
                continue;
            }
            // ¿La rueda está sobre un bache? Su punto de anclaje en planta, con su marco.
            const sim::SimWorld::WheelPose wp = world.car_wheel(k);
            const double wx = pose.x + wp.attach_x * std::cos(yaw) + wp.attach_z * std::sin(yaw);
            const double wz = pose.z - wp.attach_x * std::sin(yaw) + wp.attach_z * std::cos(yaw);
            const sim::StageReliefFrame f = sim::stage_relief_frame(track, run.s, wx, wz);
            const sim::StageRoughFrame rf = sim::stage_rough_frame(track, f);
            if (sim::stage_rough_parts(track, rf, f.s, f.t).bump != 0.0) {
                sample.bump_compression = std::max(sample.bump_compression, w.compression);
            }
        }
        sample.grounded = sample.airborne == 0;
        out.samples.push_back(sample);
        out.always_on_road = out.always_on_road && run.on_road;
        // Tras la meta, al llegar al final pedido o al pararse (v_ref vale 0 al final de la frenada
        // tras la meta: unas ventanas con el coche parado darían rms 0).
        const bool stopped = run.finish_step >= 0 && t.speed < 2.0f;
        if (run.s > end_s || stopped || (extra == 0.0 && run.finish_step >= 0)) {
            break;
        }
    }
    out.run = *world.stage_run();
    return out;
}

// La vibración de una zona [s0, s1) por el método del consultor: ay menos su media móvil
// centrada de 1 s; ventanas de 1 s seguidas con el centro en la zona, en carretera, con las
// cuatro ruedas apoyadas (contact: con load ≤ 0 como «sin apoyo», el microrrelieve de hoy deja
// fuera casi todas, también sin la capa; ver el informe), con impact ≤ 0,15 m/s y |ay| ≤ 25 m/s² en
// ±1 s y sin recolocación en ±2 s. La mediana de su rms.
struct Vibration {
    double median = 0.0; // m/s² rms
    int windows = 0;
    int excluded = 0; // de la zona, fuera por alguna condición
    double excluded_worst_ay = 0.0;
    double excluded_worst_impact = 0.0;
};

inline Vibration vibration(const Pass& pass, double s0, double s1) {
    constexpr int kWindow = sim::kStepsPerSecond;
    const std::vector<PassSample>& x = pass.samples;
    const int n = static_cast<int>(x.size());
    std::vector<double> filtered(x.size(), 0.0);
    // Media móvil centrada de 1 s (±120 pasos), con suma acumulada.
    std::vector<double> sum(x.size() + 1, 0.0);
    for (int i = 0; i < n; ++i) {
        sum[static_cast<std::size_t>(i) + 1] = sum[static_cast<std::size_t>(i)] + x[i].ay;
    }
    const int half = kWindow / 2;
    for (int i = half; i + half < n; ++i) {
        const double mean =
            (sum[static_cast<std::size_t>(i + half)] - sum[static_cast<std::size_t>(i - half)]) /
            kWindow;
        filtered[static_cast<std::size_t>(i)] = x[static_cast<std::size_t>(i)].ay - mean;
    }
    Vibration out;
    std::vector<double> rms;
    for (int start = kWindow + half; start + 2 * kWindow + half < n; start += kWindow) {
        const double centre = x[static_cast<std::size_t>(start + half)].s;
        if (!(centre >= s0 && centre < s1)) {
            continue;
        }
        bool clean = true;
        double worst_ay = 0.0;
        double worst_impact = 0.0;
        for (int i = start - kWindow; i < start + 2 * kWindow; ++i) {
            const PassSample& p = x[static_cast<std::size_t>(i)];
            worst_ay = std::max(worst_ay, static_cast<double>(std::abs(p.ay)));
            worst_impact = std::max(worst_impact, static_cast<double>(p.impact));
        }
        clean = worst_ay <= 25.0 && worst_impact <= 0.15;
        const int r0 = std::max(0, start - 2 * kWindow);
        const int r1 = std::min(n - 1, start + 3 * kWindow);
        clean = clean &&
                x[static_cast<std::size_t>(r0)].resets == x[static_cast<std::size_t>(r1)].resets;
        double acc = 0.0;
        for (int i = start; i < start + kWindow; ++i) {
            const PassSample& p = x[static_cast<std::size_t>(i)];
            clean = clean && p.on_road && p.grounded;
            acc += filtered[static_cast<std::size_t>(i)] * filtered[static_cast<std::size_t>(i)];
        }
        if (!clean) {
            ++out.excluded;
            out.excluded_worst_ay = std::max(out.excluded_worst_ay, worst_ay);
            out.excluded_worst_impact = std::max(out.excluded_worst_impact, worst_impact);
            continue;
        }
        rms.push_back(std::sqrt(acc / kWindow));
    }
    out.windows = static_cast<int>(rms.size());
    if (!rms.empty()) {
        std::sort(rms.begin(), rms.end());
        const std::size_t m = rms.size() / 2;
        out.median = rms.size() % 2 == 1 ? rms[m] : 0.5 * (rms[m - 1] + rms[m]);
    }
    return out;
}

// Criterio 2: el episodio más largo (pasos) con dos o más ruedas sin contacto (en el aire) y con
// dos o más sin carga (contact = 0 o load ≤ 0), fuera de la zona de cada salto, y la mayor
// compresión de una rueda (m).
struct Flights {
    int longest = 0; // en el aire
    double longest_s = 0.0;
    int longest_unloaded = 0;
    double longest_unloaded_s = 0.0;
    double max_compression = 0.0;
    double max_compression_s = 0.0;
    double bump_compression = 0.0; // la mayor de una rueda sobre un bache
    double bump_compression_s = 0.0;
    int excluded = 0; // pasos en las zonas de los saltos
};

inline Flights flights(const Pass& pass, const std::vector<sim::ReferenceJump>& jumps) {
    Flights out;
    int run = 0;
    int run_unloaded = 0;
    for (const PassSample& p : pass.samples) {
        if (p.bump_compression > out.bump_compression) {
            out.bump_compression = p.bump_compression;
            out.bump_compression_s = p.s;
        }
        bool in_jump = false;
        for (const sim::ReferenceJump& j : jumps) {
            in_jump = in_jump || (p.s >= j.s_start - sim::kStageBumpJumpBefore &&
                                  p.s <= j.s_end + sim::kStageBumpJumpAfter);
        }
        out.excluded += in_jump ? 1 : 0;
        run = !in_jump && p.airborne >= 2 ? run + 1 : 0;
        if (run > out.longest) {
            out.longest = run;
            out.longest_s = p.s;
        }
        run_unloaded = !in_jump && p.unloaded >= 2 ? run_unloaded + 1 : 0;
        if (run_unloaded > out.longest_unloaded) {
            out.longest_unloaded = run_unloaded;
            out.longest_unloaded_s = p.s;
        }
        if (p.max_compression > out.max_compression) {
            out.max_compression = p.max_compression;
            out.max_compression_s = p.s;
        }
    }
    return out;
}

} // namespace rally::tests
