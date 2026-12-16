// manejo-2 (lote 11), parte 2 (docs/prompts/fase-3/manejo-2.md; revisión de la tarea en
// mensajes/lote-11/manejo-2-revision.md, cambios 5 y 13): el coche nuevo,
// data/cars/mid_awd_turbo.car, frente al del lote 10 (mid_awd_turbo_lote10.car) y al del alabeo de
// antes (mid_awd_turbo_alabeo_antes.car), en dos guiones que miden las barras y no el turbo (el
// motor va a 5000 rpm o más, donde los dos turbos dan la misma presión; P3 lo comprueba bit a bit):
// - 2.3, salida de curva en grava: el pico de |β| tras dar gas a fondo en el vértice es menor que
//   con los otros dos;
// - 2.4, escalón de volante a 60 km/h en asfalto: el tiempo hasta el 63 % de la guiñada estable no
//   es mayor que con el del lote 10 («pesado»).
// Sin ayuda de dirección, sin control de tracción y con caja secuencial. Se informa, sin criterio,
// la salida en 2ª desde 35, 40 y 45 km/h con los tres coches y con el del lote 10 con el turbo a
// 3000 rpm (separa el turbo de las barras).

#include "car_worlds.h"
#include "io/recording.h"
#include "sim/car_data.h"
#include "sim/jolt_runtime.h"
#include "sim/sim_input.h"
#include "sim/sim_world.h"
#include "sim/steer_assist.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

namespace {

using rally::sim::CarData;
using rally::sim::GearboxMode;
using rally::sim::kAxisMax;
using rally::sim::kStepsPerSecond;
using rally::sim::SimInput;
using rally::sim::SimWorld;
using rally::sim::Surface;
using rally::sim::WorldDesc;

constexpr double kPi = 3.14159265358979323846;
constexpr double kDeg = 180.0 / kPi;
constexpr double kGravity = 9.81;
constexpr double kKmh = 1.0 / 3.6;

std::string car_bytes(const char* name) {
    std::string bytes;
    std::string error;
    REQUIRE(rally::io::read_file(std::string(RALLY_SOURCE_DIR "/data/cars/") + name + ".car", bytes,
                                 error));
    return bytes;
}

CarData load(const std::string& bytes, const char* name) {
    return rally::sim::load_car_or_abort(bytes, name, rally::sim::CarKeys::Full);
}

// El coche del lote 10 con el turbo del coche nuevo (3000/4500 rpm): el contenido de
// mid_awd_turbo_umbral3000.car, sin depender de ese archivo (tests/platform lo usa; cambio 8).
CarData lote10_turbo3000() {
    std::string bytes = car_bytes("mid_awd_turbo_lote10");
    const auto replace = [&](const char* from, const char* to) {
        const std::size_t at = bytes.find(from);
        REQUIRE(at != std::string::npos);
        bytes.replace(at, std::string(from).size(), to);
    };
    replace("threshold_rpm = 3500", "threshold_rpm = 3000");
    replace("full_rpm = 5000", "full_rpm = 4500");
    return load(bytes, "mid_awd_turbo_lote10 con el turbo a 3000");
}

SimInput axes(double steer, double throttle) {
    SimInput in;
    in.steer = static_cast<std::int16_t>(std::clamp(steer, -1.0, 1.0) * kAxisMax);
    in.throttle = static_cast<std::int16_t>(std::clamp(throttle, 0.0, 1.0) * kAxisMax);
    return in;
}

double horizontal_speed(const SimWorld& world) {
    const rally::sim::BodyVelocity v = world.car_velocity();
    return std::sqrt(static_cast<double>(v.vx * v.vx + v.vz * v.vz));
}

WorldDesc open_world(const CarData& car, Surface surface, double kmh, int gear) {
    WorldDesc desc = rally::tests::flat_world(surface, false, static_cast<float>(kmh * kKmh));
    desc.bodies[0].half_x = 400.0f;
    desc.bodies[0].half_z = 400.0f;
    desc.bodies[0].z = 0.0;
    desc.car_data = car;
    desc.car_spawn.gear = static_cast<std::int8_t>(gear);
    desc.aids.gearbox = GearboxMode::Sequential; // sin ayuda de dirección ni control de tracción
    return desc;
}

struct Exit {
    double beta_peak_deg = 0.0; // |β| máximo en los 3 s tras el vértice
    double apex_kmh = 0.0;      // al dar gas
    double apex_rpm = 0.0;
    double min_rpm = 1e9;       // desde el vértice
    double held_steer = 0.0;    // dirección media en el último segundo del apoyo
    double lateral_g = 0.0;     // a_lat media en ese segundo
    double held_beta_deg = 0.0; // |β| medio en ese segundo
    double held_yaw_dps = 0.0;  // guiñada media en ese segundo
    double end_kmh = 0.0;       // a los 3 s
    std::uint64_t hash = 0;     // state_hash al final (P3)
};

// 2.3: grava, en `gear` a `kmh`. Apoyo de 3 s a la derecha: la dirección sigue 0,45 g con un
// integrador y el gas sujeta la velocidad con un PI. En el vértice, gas a fondo y la dirección
// vuelve a 0 en 1,5 s (lineal desde la del apoyo). |β| máximo en los 3 s siguientes.
Exit corner_exit(const CarData& car, double kmh, int gear) {
    SimWorld world;
    world.build(open_world(car, Surface::Gravel, kmh, gear));
    world.seal();
    world.set_telemetry(true);
    double steer = 0.15;
    double integral = 0.0;
    double steer_sum = 0.0;
    double lateral_sum = 0.0;
    double beta_sum = 0.0;
    double yaw_sum = 0.0;
    int held = 0;
    constexpr int kHold = 3 * kStepsPerSecond;
    for (int s = 0; s < kHold; ++s) {
        const double error = kmh * kKmh - horizontal_speed(world);
        integral = std::clamp(integral + error / kStepsPerSecond, -2.0, 2.0);
        world.step(axes(steer, 0.5 * error + 0.5 * integral));
        const double a_lat = world.telemetry().a_right / kGravity;
        steer = std::clamp(steer + 0.5 * (0.45 - a_lat) / kStepsPerSecond, 0.0, 1.0);
        if (s >= kHold - kStepsPerSecond) {
            steer_sum += steer;
            lateral_sum += a_lat;
            beta_sum += std::abs(static_cast<double>(world.telemetry().beta)) * kDeg;
            yaw_sum += static_cast<double>(world.telemetry().yaw_rate) * kDeg;
            ++held;
        }
    }
    Exit out;
    out.held_steer = steer_sum / held;
    out.lateral_g = lateral_sum / held;
    out.held_beta_deg = beta_sum / held;
    out.held_yaw_dps = yaw_sum / held;
    out.apex_kmh = horizontal_speed(world) / kKmh;
    out.apex_rpm = world.car_controller().drivetrain().engine_omega * 30.0 / kPi;
    constexpr int kUnwind = 3 * kStepsPerSecond / 2;
    for (int s = 0; s < 3 * kStepsPerSecond; ++s) {
        const double fraction = s < kUnwind ? 1.0 - static_cast<double>(s) / kUnwind : 0.0;
        world.step(axes(steer * fraction, 1.0));
        out.beta_peak_deg = std::max(out.beta_peak_deg,
                                     std::abs(static_cast<double>(world.telemetry().beta)) * kDeg);
        out.min_rpm =
            std::min(out.min_rpm, world.car_controller().drivetrain().engine_omega * 30.0 / kPi);
    }
    out.end_kmh = horizontal_speed(world) / kKmh;
    out.hash = world.state_hash();
    return out;
}

struct Step {
    double t63 = -1.0; // s desde el escalón hasta el 63 % de la guiñada estable (interpolado)
    double steady_yaw_dps = 0.0; // media en [2,5; 3] s
    double lateral_g = 0.0;      // a_lat media en ese tramo
    double min_rpm = 1e9;
    double throttle = 0.0; // el que sujeta 60 km/h en recta
    std::uint64_t hash = 0;
};

// 2.4: asfalto, 2ª a 60 km/h (5648 rpm). 2 s en recta con el PI de gas; después el gas fijo en su
// media del último medio segundo y un escalón de dirección del 5 % a la derecha (unos 0,3 g).
Step step_steer(const CarData& car) {
    SimWorld world;
    world.build(open_world(car, Surface::Asphalt, 60.0, 2));
    world.seal();
    world.set_telemetry(true);
    double integral = 0.0;
    double throttle_sum = 0.0;
    int n = 0;
    for (int s = 0; s < 2 * kStepsPerSecond; ++s) {
        const double error = 60.0 * kKmh - horizontal_speed(world);
        integral = std::clamp(integral + error / kStepsPerSecond, -2.0, 2.0);
        const double throttle = std::clamp(0.5 * error + 0.5 * integral, 0.0, 1.0);
        world.step(axes(0.0, throttle));
        if (s >= 3 * kStepsPerSecond / 2) {
            throttle_sum += throttle;
            ++n;
        }
    }
    Step out;
    out.throttle = throttle_sum / n;
    std::vector<double> yaw;
    double lateral = 0.0;
    int late = 0;
    for (int s = 0; s < 3 * kStepsPerSecond; ++s) {
        world.step(axes(0.05, out.throttle));
        yaw.push_back(world.telemetry().yaw_rate);
        out.min_rpm =
            std::min(out.min_rpm, world.car_controller().drivetrain().engine_omega * 30.0 / kPi);
        if (s >= 5 * kStepsPerSecond / 2) {
            lateral += world.telemetry().a_right / kGravity;
            ++late;
        }
    }
    double steady = 0.0;
    for (std::size_t s = 5 * kStepsPerSecond / 2; s < yaw.size(); ++s) {
        steady += yaw[s];
    }
    steady /= late;
    out.steady_yaw_dps = steady * kDeg;
    out.lateral_g = lateral / late;
    // Cruce del 63 % interpolado entre el paso anterior y el que lo pasa (revisión del plan,
    // cambio 2): la muestra s es la del final del paso s + 1.
    const double level = 0.63 * steady;
    double previous = 0.0;
    for (std::size_t s = 0; s < yaw.size(); ++s) {
        if (yaw[s] >= level) {
            const double fraction = (level - previous) / (yaw[s] - previous);
            out.t63 = (static_cast<double>(s) + fraction) / kStepsPerSecond;
            break;
        }
        previous = yaw[s];
    }
    out.hash = world.state_hash();
    return out;
}

} // namespace

TEST_CASE("handling: the manejo-2 car exits a gravel corner with less drift and turns in no slower "
          "than the lote 10 car") {
    const rally::sim::JoltRuntime runtime;
    const CarData now = load(car_bytes("mid_awd_turbo"), "mid_awd_turbo");
    const CarData lote10 = load(car_bytes("mid_awd_turbo_lote10"), "mid_awd_turbo_lote10");
    const CarData before =
        load(car_bytes("mid_awd_turbo_alabeo_antes"), "mid_awd_turbo_alabeo_antes");
    const CarData lote10_3000 = lote10_turbo3000();
    std::string table;
    char row[500];

    // 2.3, en 2ª desde 56 km/h (5270 rpm); la 3ª desde 72 km/h, informada.
    const Exit exit_now = corner_exit(now, 56.0, 2);
    const Exit exit_lote10 = corner_exit(lote10, 56.0, 2);
    const Exit exit_before = corner_exit(before, 56.0, 2);
    const Exit exit_lote10_3000 = corner_exit(lote10_3000, 56.0, 2);
    const auto exit_row = [&](const char* name, const Exit& e) {
        std::snprintf(row, sizeof(row),
                      "  %s: apoyo a %.3f g con la dirección al %.1f %%, |β| %.2f° y guiñada "
                      "%.2f °/s; vértice a %.1f km/h y %.0f rpm (mín. %.0f después); |β| pico "
                      "%.2f°; a los 3 s, %.1f km/h\n",
                      name, e.lateral_g, 100.0 * e.held_steer, e.held_beta_deg, e.held_yaw_dps,
                      e.apex_kmh, e.apex_rpm, e.min_rpm, e.beta_peak_deg, e.end_kmh);
        table += row;
    };
    table += "2.3, salida de curva en grava, 2ª desde 56 km/h:\n";
    exit_row("nuevo", exit_now);
    exit_row("lote 10", exit_lote10);
    exit_row("alabeo de antes", exit_before);
    exit_row("lote 10 con el turbo a 3000", exit_lote10_3000);
    table += "  3ª desde 72 km/h (informa):\n";
    exit_row("nuevo", corner_exit(now, 72.0, 3));
    exit_row("lote 10", corner_exit(lote10, 72.0, 3));
    exit_row("alabeo de antes", corner_exit(before, 72.0, 3));

    // 2.4.
    const Step step_now = step_steer(now);
    const Step step_lote10 = step_steer(lote10);
    const Step step_before = step_steer(before);
    const Step step_lote10_3000 = step_steer(lote10_3000);
    const auto step_row = [&](const char* name, const Step& s) {
        std::snprintf(row, sizeof(row),
                      "  %s: gas %.3f; guiñada estable %.2f °/s a %.3f g; 63 %% en %.3f ms; rpm "
                      "mín. %.0f\n",
                      name, s.throttle, s.steady_yaw_dps, s.lateral_g, 1000.0 * s.t63, s.min_rpm);
        table += row;
    };
    table += "2.4, escalón del 5 % en asfalto, 2ª a 60 km/h:\n";
    step_row("nuevo", step_now);
    step_row("lote 10", step_lote10);
    step_row("alabeo de antes", step_before);
    step_row("lote 10 con el turbo a 3000", step_lote10_3000);
    std::snprintf(row, sizeof(row), "  nuevo frente al lote 10: %+.3f ms\n",
                  1000.0 * (step_now.t63 - step_lote10.t63));
    table += row;

    // Informa: salida en 2ª desde 35–45 km/h (por debajo de 5000 rpm, el turbo sí cuenta).
    table += "informa, salida en 2ª desde 35, 40 y 45 km/h (|β| pico):\n";
    for (const double kmh : {35.0, 40.0, 45.0}) {
        std::snprintf(row, sizeof(row),
                      "  %.0f km/h: nuevo %.2f°, lote 10 %.2f°, alabeo de antes %.2f°, lote 10 "
                      "con el turbo a 3000 %.2f°\n",
                      kmh, corner_exit(now, kmh, 2).beta_peak_deg,
                      corner_exit(lote10, kmh, 2).beta_peak_deg,
                      corner_exit(before, kmh, 2).beta_peak_deg,
                      corner_exit(lote10_3000, kmh, 2).beta_peak_deg);
        table += row;
    }
    MESSAGE("manejo-2, parte 2 (sin ayudas, secuencial):\n", table);

    // P3: a 5000 rpm o más los dos turbos dan la misma presión; el guion no mide el turbo.
    CHECK(exit_lote10.apex_rpm >= 5000.0);
    CHECK(exit_lote10.min_rpm >= 5000.0);
    CHECK(step_lote10.min_rpm >= 5000.0);
    CHECK(exit_lote10.hash == exit_lote10_3000.hash);
    CHECK(step_lote10.hash == step_lote10_3000.hash);
    // El guion vale: el apoyo llega a 0,45 g y el escalón queda por debajo de 0,4 g.
    CHECK(std::abs(exit_now.lateral_g - 0.45) <= 0.03);
    CHECK(std::abs(exit_lote10.lateral_g - 0.45) <= 0.03);
    CHECK(std::abs(exit_before.lateral_g - 0.45) <= 0.03);
    CHECK(step_now.lateral_g < 0.4);
    CHECK(step_lote10.lateral_g < 0.4);
    REQUIRE(step_now.t63 > 0.0);
    REQUIRE(step_lote10.t63 > 0.0);
    // 2.3 y 2.4.
    CHECK(exit_now.beta_peak_deg < exit_lote10.beta_peak_deg);
    CHECK(exit_now.beta_peak_deg < exit_before.beta_peak_deg);
    CHECK(step_now.t63 <= step_lote10.t63);
}
