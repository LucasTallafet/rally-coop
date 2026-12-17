// Tarea 2.6: motor, turbo, embrague, caja y diferenciales (sim/drivetrain.h), y su resolución
// acoplada con las ruedas en el controlador. Criterios 1–11 del prompt de la 2.6 y la tabla de
// regímenes del plan (mensajes/2.6-plan.md).

#include "car_worlds.h"
#include "io/recording.h"
#include "sim/car_controller.h"
#include "sim/car_data.h"
#include "sim/demo_world.h"
#include "sim/drivetrain.h"
#include "sim/jolt_runtime.h"
#include "sim/sim_input.h"
#include "sim/sim_world.h"
#include "sim/tire.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

namespace {

using rally::sim::CarData;
using rally::sim::DrivetrainOutput;
using rally::sim::GearboxMode;
using rally::sim::kAxisMax;
using rally::sim::kStepsPerSecond;
using rally::sim::kWheelCount;
using rally::sim::SimInput;
using rally::sim::SimWorld;
using rally::sim::Surface;
using rally::sim::WorldDesc;
using rally::tests::flat_world;
using rally::tests::reference_car;

constexpr double kPi = 3.14159265358979323846;
constexpr std::array kAllSurfaces = {Surface::Asphalt, Surface::Dirt, Surface::Gravel,
                                     Surface::Snow, Surface::Sand};
constexpr double kRpm = kPi / 30.0; // rad/s por rpm
constexpr double kKmh = 1.0 / 3.6;  // m/s por km/h

const CarData& data_car(const char* name) {
    static std::array<CarData, 4> cars{};
    static std::array<bool, 4> loaded{};
    static const std::array<const char*, 4> names = {"mid_awd_turbo", "front_awd_turbo_5cyl",
                                                     "front_rwd_na", "front_awd_turbo_groupa"};
    for (std::size_t i = 0; i < names.size(); ++i) {
        if (std::string(names[i]) == name) {
            if (!loaded[i]) {
                std::string bytes;
                std::string error;
                const std::string path =
                    std::string(RALLY_SOURCE_DIR "/data/cars/") + name + ".car";
                REQUIRE(rally::io::read_file(path, bytes, error));
                cars[i] = rally::sim::load_car_or_abort(bytes, name, rally::sim::CarKeys::Full);
                loaded[i] = true;
            }
            return cars[i];
        }
    }
    FAIL("coche desconocido");
    return cars[0];
}

SimInput input(double throttle, double brake = 0.0, double steer = 0.0, std::uint16_t buttons = 0) {
    SimInput in;
    in.throttle = static_cast<std::int16_t>(std::clamp(throttle, 0.0, 1.0) * kAxisMax);
    in.brake = static_cast<std::int16_t>(std::clamp(brake, 0.0, 1.0) * kAxisMax);
    in.steer = static_cast<std::int16_t>(std::clamp(steer, -1.0, 1.0) * kAxisMax);
    in.buttons = buttons;
    return in;
}

// Coche de `car` en una losa de `surface` de `length` m, a `speed` m/s, en la marcha `gear`
// (por defecto, la que da la velocidad) y con la caja `mode`.
WorldDesc drive_world(Surface surface, double speed = 0.0,
                      std::int8_t gear = rally::sim::kSpawnGearBySpeed,
                      GearboxMode mode = GearboxMode::Automatic, double length = 600.0,
                      const CarData& car = reference_car()) {
    WorldDesc desc = flat_world(surface, false, static_cast<float>(speed));
    desc.bodies[0] = rally::tests::slab(surface, false, length);
    desc.car_data = car;
    desc.car_spawn.gear = gear;
    desc.aids.gearbox = mode;
    return desc;
}

double rpm(const SimWorld& world) {
    return world.car_controller().drivetrain().engine_omega / kRpm;
}

double speed(const SimWorld& world) {
    const rally::sim::BodyVelocity v = world.car_velocity();
    return std::hypot(static_cast<double>(v.vx), static_cast<double>(v.vz));
}

// Velocidad hacia delante (−z del coche) del centro de masas.
double forward_speed(const SimWorld& world) {
    const rally::sim::BodyPose p = world.car_pose();
    const rally::sim::BodyVelocity v = world.car_velocity();
    // Adelante = rotación · (0, 0, −1).
    const double qx = p.qx;
    const double qy = p.qy;
    const double qz = p.qz;
    const double qw = p.qw;
    const double fx = -(2.0 * (qx * qz + qw * qy));
    const double fz = -(1.0 - 2.0 * (qx * qx + qy * qy));
    return v.vx * fx + v.vz * fz;
}

void run(SimWorld& world, const SimInput& in, int steps) {
    for (int i = 0; i < steps; ++i) {
        world.step(in);
    }
}

// Pulsa un botón un paso y espera a que termine el cambio (si lo hay).
void press(SimWorld& world, std::uint16_t button, const SimInput& hold = SimInput{}) {
    SimInput in = hold;
    in.buttons = static_cast<std::uint16_t>(in.buttons | button);
    world.step(in);
    for (int i = 0; i < world.car_controller().car().shift_steps; ++i) {
        world.step(hold);
    }
}

// Ningún subpaso sin converger del LCP del tren motriz (2.6-respuesta-plan §2).
void check_lcp(const SimWorld& world) { CHECK(world.car_controller().lcp_failures_total() == 0); }

// Interpolación lineal de la tabla, independiente de la del motor.
double table_torque(const CarData& car, double omega) {
    const int n = car.torque_points;
    if (omega <= car.torque_speed[0]) {
        return car.torque_atm[0];
    }
    for (int i = 1; i < n; ++i) {
        const auto k = static_cast<std::size_t>(i);
        if (omega <= car.torque_speed[k]) {
            const double t =
                (omega - car.torque_speed[k - 1]) / (car.torque_speed[k] - car.torque_speed[k - 1]);
            return car.torque_atm[k - 1] + t * (car.torque_atm[k] - car.torque_atm[k - 1]);
        }
    }
    return car.torque_atm[static_cast<std::size_t>(n - 1)];
}

} // namespace

// --- 1. Curva --------------------------------------------------------------------------------

TEST_CASE("drivetrain: at full boost and fixed rpm the torque is the table times 1 plus g p") {
    const CarData& car = reference_car();
    double worst = 0.0;
    for (double r = 800.0; r <= 8200.0; r += 50.0) {
        const double omega = r * kRpm;
        const double expected =
            car.torque_scale * table_torque(car, omega) * (1.0 + car.boost_gain * car.boost_max);
        const double got =
            rally::sim::engine_full_torque(car, static_cast<float>(omega), car.boost_max);
        worst = std::max(worst, std::abs(got - expected) / expected);
        // A fondo y sin limitador, el par neto es el de la curva (el rozamiento es el freno motor
        // con el acelerador cerrado).
        if (r <= 8100.0) {
            const double net =
                rally::sim::engine_torque(car, static_cast<float>(omega), 1.0f, car.boost_max);
            CHECK(net == doctest::Approx(got).epsilon(1e-6));
        }
    }
    MESSAGE("par a plena presión frente a tabla × (1 + g·p): error máximo ", worst * 100.0, " %");
    CHECK(worst <= 0.01);
}

TEST_CASE("drivetrain: mid_awd_turbo peaks at 257 kW within 3 percent between 7500 and 8000 rpm") {
    const CarData& car = data_car("mid_awd_turbo");
    double best = 0.0;
    double best_rpm = 0.0;
    for (double r = 1000.0; r <= 8200.0; r += 10.0) {
        const auto omega = static_cast<float>(r * kRpm);
        const double power = rally::sim::engine_torque(car, omega, 1.0f, car.boost_max) * omega;
        if (power > best) {
            best = power;
            best_rpm = r;
        }
    }
    MESSAGE("potencia máxima ", best / 1000.0, " kW a ", best_rpm, " rpm");
    CHECK(best == doctest::Approx(257000.0).epsilon(0.03));
    CHECK(best_rpm >= 7500.0);
    CHECK(best_rpm <= 8000.0);
}

// --- 2. Turbo --------------------------------------------------------------------------------

TEST_CASE("drivetrain: at 4500 rpm the boost reaches 90 percent in 0.6 to 1.2 s and drops in 0.4") {
    const CarData& car = reference_car();
    const auto omega = static_cast<float>(4500.0 * kRpm);
    const float dt = 1.0f / kStepsPerSecond;
    const float target = rally::sim::boost_target(car, omega, 1.0f);
    float p = 0.0f;
    int rise = 0;
    while (p < 0.9f * target && rise < 10 * kStepsPerSecond) {
        p = rally::sim::turbo_step(car, p, omega, 1.0f, dt);
        ++rise;
    }
    const float released = p;
    int fall = 0;
    while (p >= 0.1f * released && fall < 10 * kStepsPerSecond) {
        p = rally::sim::turbo_step(car, p, omega, 0.0f, dt);
        ++fall;
    }
    // Por debajo del umbral, a fondo y 10 s: sin presión.
    float below = 0.0f;
    for (int s = 0; s < 10 * kStepsPerSecond; ++s) {
        below = rally::sim::turbo_step(car, below, static_cast<float>(3400.0 * kRpm), 1.0f, dt);
    }
    MESSAGE("a 4500 rpm: 90 % de ", target * 1e-5f, " bar en ",
            static_cast<double>(rise) / kStepsPerSecond, " s; al soltar, < 10 % en ",
            static_cast<double>(fall) / kStepsPerSecond, " s; a 3400 rpm a fondo, ", below * 1e-5f,
            " bar");
    CHECK(rise >= static_cast<int>(0.6 * kStepsPerSecond));
    CHECK(rise <= static_cast<int>(1.2 * kStepsPerSecond));
    CHECK(fall <= static_cast<int>(0.4 * kStepsPerSecond));
    CHECK(below < 0.2e5f);
    // Sin presión, entre el 40 y el 50 % del par a plena presión, a las mismas rpm.
    for (double r = 1000.0; r <= 8200.0; r += 500.0) {
        const auto w = static_cast<float>(r * kRpm);
        const double ratio = rally::sim::engine_full_torque(car, w, 0.0f) /
                             rally::sim::engine_full_torque(car, w, car.boost_max);
        CHECK(ratio >= 0.40);
        CHECK(ratio <= 0.50);
    }
}

TEST_CASE("drivetrain: in third at 4500 rpm a throttle step builds the boost with the lag") {
    const rally::sim::JoltRuntime runtime;
    const CarData& car = reference_car();
    // En 3ª a 4500 rpm, en la caja secuencial (sin cambios).
    const double v0 = 4500.0 * kRpm / car.gear_ratio_3 * car.wheel_radius;
    SimWorld world;
    world.build(drive_world(Surface::Asphalt, v0, 3, GearboxMode::Sequential, 2000.0));
    world.seal();
    // Medio segundo sosteniendo la velocidad con poco acelerador: presión ~0.
    run(world, input(0.12), kStepsPerSecond / 2);
    const double start_rpm = rpm(world);
    int steps = 0;
    double target = 0.0;
    double boost = 0.0;
    while (steps < 3 * kStepsPerSecond) {
        world.step(input(1.0));
        ++steps;
        const DrivetrainOutput& d = world.car_controller().drivetrain();
        target = rally::sim::boost_target(car, d.engine_omega, 1.0f);
        boost = d.boost;
        if (boost >= 0.9 * target) {
            break;
        }
    }
    const double rise = static_cast<double>(steps) / kStepsPerSecond;
    // Al soltar, < 10 % de la presión del momento.
    const double released = world.car_controller().drivetrain().boost;
    int fall = 0;
    while (world.car_controller().drivetrain().boost >= 0.1 * released && fall < kStepsPerSecond) {
        world.step(SimInput{});
        ++fall;
    }
    MESSAGE("en 3ª desde ", start_rpm, " rpm: 90 % de la presión objetivo en ", rise, " s (a ",
            rpm(world), " rpm); al soltar, < 10 % en ", static_cast<double>(fall) / kStepsPerSecond,
            " s");
    CHECK(rise >= 0.6);
    CHECK(rise <= 1.2);
    CHECK(fall <= static_cast<int>(0.4 * kStepsPerSecond));
    check_lcp(world);
}

// --- 3. Salida desde parado ------------------------------------------------------------------

namespace {

struct Launch {
    double to_100 = -1.0; // s, −1 si no llega
    double min_rpm = 1e9;
    double max_rpm = 0.0;
};

Launch launch(Surface surface, const CarData& car = reference_car(), double kmh = 100.0) {
    SimWorld world;
    world.build(drive_world(surface, 0.0, rally::sim::kSpawnGearBySpeed, GearboxMode::Automatic,
                            2000.0, car));
    world.seal();
    run(world, SimInput{}, kStepsPerSecond); // se asienta
    Launch out;
    for (int s = 0; s < 20 * kStepsPerSecond; ++s) {
        world.step(input(1.0));
        out.min_rpm = std::min(out.min_rpm, rpm(world));
        out.max_rpm = std::max(out.max_rpm, rpm(world));
        if (speed(world) >= kmh * kKmh) {
            out.to_100 = static_cast<double>(s + 1) / kStepsPerSecond;
            break;
        }
    }
    check_lcp(world);
    return out;
}

} // namespace

TEST_CASE(
    "drivetrain: launching flat out the rpm never drop below idle and 0 to 100 is 2.8 to 4.5 s") {
    const rally::sim::JoltRuntime runtime;
    std::string table;
    for (const Surface surface : {Surface::Asphalt, Surface::Gravel}) {
        const Launch l = launch(surface);
        char row[160];
        std::snprintf(row, sizeof(row), "%s: 0-100 en %.2f s, rpm mínimas %.0f\n",
                      rally::sim::surface_name(surface), l.to_100, l.min_rpm);
        table += row;
        CHECK(l.min_rpm >= 950.0);
        if (surface == Surface::Asphalt) {
            CHECK(l.to_100 >= 2.8);
            CHECK(l.to_100 <= 4.5);
        }
    }
    MESSAGE("salida desde parado a fondo (automático):\n", table);
}

// --- 4. Velocidad punta ----------------------------------------------------------------------

TEST_CASE("drivetrain: top speed on a long flat road is 200 to 230 km/h") {
    const rally::sim::JoltRuntime runtime;
    const CarData& car = reference_car();
    SimWorld world;
    world.build(drive_world(Surface::Asphalt, 0.0, rally::sim::kSpawnGearBySpeed,
                            GearboxMode::Automatic, 6000.0));
    world.seal();
    double top = 0.0;
    double top_rpm = 0.0;
    int gear = 0;
    for (int s = 0; s < 90 * kStepsPerSecond; ++s) {
        world.step(input(1.0));
        if (speed(world) > top) {
            top = speed(world);
            top_rpm = rpm(world);
            gear = world.car_controller().gear();
        }
    }
    // Con el aire sin límite de rpm: potencia = resistencia.
    const double drag_power_at_top =
        0.5 * rally::sim::kAirDensity * car.cda * top * top * top +
        car.tire(Surface::Asphalt).rolling_resistance * car.mass * 9.81 * top;
    const std::string limit = top_rpm >= 8100.0 ? "limitador" : "aire";
    MESSAGE("velocidad punta ", top / kKmh, " km/h en ", gear, "ª a ", top_rpm,
            " rpm; aire y rodadura piden ", drag_power_at_top / 1000.0, " kW: la limita el ",
            limit);
    CHECK(top / kKmh >= 200.0);
    CHECK(top / kKmh <= 230.0);
    check_lcp(world);
}

// --- 5. Automático ---------------------------------------------------------------------------

TEST_CASE("drivetrain: the automatic goes 1 to 5 in order flat out and never shifts down") {
    const rally::sim::JoltRuntime runtime;
    SimWorld world;
    world.build(drive_world(Surface::Asphalt, 0.0, rally::sim::kSpawnGearBySpeed,
                            GearboxMode::Automatic, 4000.0));
    world.seal();
    std::vector<int> gears = {world.car_controller().gear()};
    std::string speeds;
    for (int s = 0; s < 60 * kStepsPerSecond && speed(world) < 180.0 * kKmh; ++s) {
        world.step(input(1.0));
        const int g = world.car_controller().gear();
        if (g != gears.back()) {
            gears.push_back(g);
            speeds += std::to_string(g) + "ª a " +
                      std::to_string(static_cast<int>(speed(world) / kKmh + 0.5)) + " km/h; ";
        }
    }
    MESSAGE("cambios a fondo hasta 180 km/h: ", speeds);
    CHECK(speed(world) >= 180.0 * kKmh);
    REQUIRE(gears.size() == 5);
    for (std::size_t i = 0; i < gears.size(); ++i) {
        CHECK(gears[i] == static_cast<int>(i) + 1);
    }
    check_lcp(world);
}

TEST_CASE("drivetrain: the automatic cruising at 90 km/h for 20 s shifts at most once") {
    const rally::sim::JoltRuntime runtime;
    SimWorld world;
    world.build(drive_world(Surface::Asphalt, 90.0 * kKmh, rally::sim::kSpawnGearBySpeed,
                            GearboxMode::Automatic, 2000.0));
    world.seal();
    int changes = 0;
    int last = world.car_controller().gear();
    double throttle_sum = 0.0;
    for (int s = 0; s < 20 * kStepsPerSecond; ++s) {
        // Acelerador que sostiene 90 km/h (proporcional, alrededor de lo que pide el crucero).
        const double throttle = std::clamp(0.15 + 0.5 * (90.0 * kKmh - speed(world)), 0.0, 1.0);
        throttle_sum += throttle;
        world.step(input(throttle));
        if (world.car_controller().gear() != last) {
            ++changes;
            last = world.car_controller().gear();
        }
    }
    MESSAGE("crucero a 90 km/h 20 s: ", changes, " cambios, en ", last, "ª a ", rpm(world),
            " rpm, acelerador medio ", throttle_sum / (20.0 * kStepsPerSecond));
    CHECK(changes <= 1);
    // Y con medio acelerador fijo desde 90 km/h, sin cazar marchas: solo sube.
    SimWorld half;
    half.build(drive_world(Surface::Asphalt, 90.0 * kKmh, rally::sim::kSpawnGearBySpeed,
                           GearboxMode::Automatic, 4000.0));
    half.seal();
    int down = 0;
    last = half.car_controller().gear();
    for (int s = 0; s < 20 * kStepsPerSecond; ++s) {
        half.step(input(0.5));
        const int g = half.car_controller().gear();
        down += g < last ? 1 : 0;
        last = g;
    }
    MESSAGE("medio acelerador fijo 20 s desde 90 km/h: ", half.car_controller().gear(), "ª a ",
            speed(half) / kKmh, " km/h, ", down, " reducciones");
    CHECK(down == 0);
    check_lcp(world);
    check_lcp(half);
}

TEST_CASE("drivetrain: in a drift the automatic holds the upshift at most 0.75 s and never sits "
          "on the limiter") {
    const rally::sim::JoltRuntime runtime;
    // manejo-2 (lote 11; revisión de la tarea, cambio 1): el mismo escenario, con los mismos CHECK,
    // también con data/cars/mid_awd_turbo.car, el coche que ajusta el manejo (reference.car no
    // cambia con él). Es la prueba de derrape de la tarea: si falla con el coche nuevo, parada.
    for (const bool lucas : {false, true}) {
        const CarData& car = lucas ? data_car("mid_awd_turbo") : reference_car();
        const std::string car_name = lucas ? "mid_awd_turbo.car" : "reference.car";
        INFO(car_name);
        // En grava, en 2ª a 65 km/h, con el 60 % de acelerador y la dirección a fondo sin ayuda: la
        // trasera sale y el coche derrapa con las rpm por encima de las de subir (7280 con ese
        // acelerador) y por debajo de la espera máxima (8000).
        WorldDesc desc =
            drive_world(Surface::Gravel, 65.0 * kKmh, 2, GearboxMode::Automatic, 600.0, car);
        desc.bodies[0].half_x = 400.0f;
        desc.bodies[0].half_z = 400.0f;
        desc.bodies[0].z = 0.0;
        SimWorld world;
        world.build(desc);
        world.seal();
        world.set_telemetry(true);
        int hold = 0;
        int max_hold = 0;
        int at_limit = 0;
        int max_at_limit = 0;
        int max_beta_steps = 0;
        bool held = false;
        bool shifted_in_drift = false;
        double max_beta = 0.0;
        for (int s = 0; s < 6 * kStepsPerSecond; ++s) {
            world.step(input(0.6, 0.0, 1.0));
            const rally::sim::CarTelemetry& t = world.telemetry();
            const double beta = std::abs(t.beta) * 180.0 / kPi;
            max_beta = std::max(max_beta, beta);
            if (beta > 10.0) {
                ++max_beta_steps;
            }
            if (t.drift_hold) {
                held = true;
                ++hold;
                max_hold = std::max(max_hold, hold);
            } else {
                if (hold > 0 && t.shifting && beta > 10.0) {
                    shifted_in_drift = true;
                }
                hold = 0;
            }
            at_limit = rpm(world) >= 8100.0 ? at_limit + 1 : 0;
            max_at_limit = std::max(max_at_limit, at_limit);
        }
        MESSAGE(car_name, ", derrape en grava: |β| máx. ", max_beta, "°, ", max_beta_steps,
                " pasos con |β| > 10°; subida retrasada ",
                static_cast<double>(max_hold) / kStepsPerSecond, " s como mucho (",
                shifted_in_drift ? "cambia en el derrape al acabar la espera" : "",
                "); en el limitador ", static_cast<double>(max_at_limit) / kStepsPerSecond,
                " s seguidos como mucho");
        REQUIRE(held);                           // el guion tiene que provocar la espera
        CHECK(max_hold == car.drift_hold_steps); // llega a la espera completa y cambia
        CHECK(shifted_in_drift);
        CHECK(max_at_limit <= kStepsPerSecond / 10);
        check_lcp(world);
    }
}

TEST_CASE("drivetrain: the automatic holds an upshift in a drift for the file time, not on the "
          "limiter") {
    const CarData& car = reference_car();
    rally::sim::DrivetrainState state;
    rally::sim::drivetrain_reset(car, state);
    state.gear = 2;
    state.target_gear = 2;
    rally::sim::GearboxInput in;
    in.throttle = 1.0f;
    in.drifting = true;
    // 7900 rpm en 2ª (por encima de subir, 7800, y por debajo de la espera máxima, 8000).
    in.drive_speed = static_cast<float>(7900.0 * kRpm) / car.gear_ratio_2;
    state.engine_omega = static_cast<float>(7900.0 * kRpm);
    int held = 0;
    while (state.target_gear == 2 && held < 10 * kStepsPerSecond) {
        rally::sim::update_gearbox(car, in, state);
        held += state.target_gear == 2 ? 1 : 0;
    }
    MESSAGE("espera en derrape a 7900 rpm: ", held, " pasos (", car.drift_hold_steps,
            " del archivo)");
    CHECK(held == car.drift_hold_steps);
    // Cerca del limitador (8050 rpm) no espera.
    rally::sim::drivetrain_reset(car, state);
    state.gear = 2;
    state.target_gear = 2;
    in.drive_speed = static_cast<float>(8050.0 * kRpm) / car.gear_ratio_2;
    state.engine_omega = static_cast<float>(8050.0 * kRpm);
    rally::sim::update_gearbox(car, in, state);
    CHECK(state.target_gear == 3);
}

// --- 6. Secuencial ---------------------------------------------------------------------------

TEST_CASE("drivetrain: a sequential shift lasts the file time and an over-revving downshift is "
          "rejected") {
    const rally::sim::JoltRuntime runtime;
    const CarData& car = reference_car();
    SimWorld world;
    world.build(drive_world(Surface::Asphalt, 60.0 * kKmh, 2, GearboxMode::Sequential, 2000.0));
    world.seal();
    run(world, input(0.3), kStepsPerSecond / 2);
    SimInput up = input(0.3, 0.0, 0.0, rally::sim::kButtonShiftUp);
    world.step(up);
    int steps = 1;
    while (world.car_controller().gear() == 2 && steps < kStepsPerSecond) {
        CHECK(world.car_controller().drivetrain().shifting);
        world.step(input(0.3));
        ++steps;
    }
    const int expected = static_cast<int>(car.shift_time * kStepsPerSecond + 0.5);
    MESSAGE("cambio de 2ª a 3ª: ", steps, " pasos (archivo: ", car.shift_time, " s = ", expected,
            " pasos)");
    CHECK(world.car_controller().gear() == 3);
    CHECK(std::abs(steps - expected) <= 1);

    // En 3ª a 7500 rpm, bajar a 2ª pasaría de 10 000 rpm: se rechaza.
    SimWorld fast;
    const double v = 7500.0 * kRpm / car.gear_ratio_3 * car.wheel_radius;
    fast.build(drive_world(Surface::Asphalt, v, 3, GearboxMode::Sequential, 2000.0));
    fast.seal();
    press(fast, rally::sim::kButtonShiftDown, input(0.3));
    MESSAGE("reducción a 2ª en 3ª a ", rpm(fast), " rpm: queda en ", fast.car_controller().gear(),
            "ª");
    CHECK(fast.car_controller().gear() == 3);
    check_lcp(world);
    check_lcp(fast);
}

// --- 7. Punto muerto y marcha atrás (D4) -----------------------------------------------------

TEST_CASE("drivetrain: from first at rest both modes go N, R and back, and reverse drives back") {
    const rally::sim::JoltRuntime runtime;
    for (const GearboxMode mode : {GearboxMode::Automatic, GearboxMode::Sequential}) {
        INFO("modo ", std::string(mode == GearboxMode::Automatic ? "automático" : "secuencial"));
        SimWorld world;
        world.build(drive_world(Surface::Asphalt, 0.0, rally::sim::kSpawnGearBySpeed, mode));
        world.seal();
        run(world, SimInput{}, kStepsPerSecond / 2);
        REQUIRE(world.car_controller().gear() == 1);
        press(world, rally::sim::kButtonShiftDown);
        CHECK(world.car_controller().gear() == rally::sim::kNeutralGear);
        press(world, rally::sim::kButtonShiftDown);
        CHECK(world.car_controller().gear() == rally::sim::kReverseGear);
        // En R, el acelerador lleva el coche hacia atrás.
        run(world, input(0.6), 2 * kStepsPerSecond);
        CHECK(forward_speed(world) < -2.0);
        run(world, input(0.0, 1.0), 3 * kStepsPerSecond); // parado
        press(world, rally::sim::kButtonShiftUp);
        CHECK(world.car_controller().gear() == rally::sim::kNeutralGear);
        press(world, rally::sim::kButtonShiftUp);
        CHECK(world.car_controller().gear() == 1);
        check_lcp(world);
    }
}

TEST_CASE("drivetrain: in neutral flat out the engine reaches the limiter and the car gets no "
          "torque") {
    const rally::sim::JoltRuntime runtime;
    SimWorld world;
    world.build(drive_world(Surface::Asphalt, 0.0, rally::sim::kNeutralGear));
    world.seal();
    run(world, SimInput{}, kStepsPerSecond / 2);
    const rally::sim::BodyPose start = world.car_pose();
    double max_rpm = 0.0;
    double max_wheel_torque = 0.0;
    for (int s = 0; s < 3 * kStepsPerSecond; ++s) {
        world.step(input(1.0));
        max_rpm = std::max(max_rpm, rpm(world));
        const DrivetrainOutput& d = world.car_controller().drivetrain();
        max_wheel_torque =
            std::max({max_wheel_torque, std::abs(static_cast<double>(d.axle_torque[0])),
                      std::abs(static_cast<double>(d.axle_torque[1]))});
    }
    const rally::sim::BodyPose end = world.car_pose();
    const double moved = std::hypot(end.x - start.x, end.z - start.z);
    MESSAGE("en N a fondo: rpm máximas ", max_rpm, ", par a los ejes ", max_wheel_torque,
            " N·m, desplazamiento ", moved * 1000.0, " mm");
    CHECK(max_rpm >= 8100.0);
    CHECK(max_rpm <= 8200.0);
    CHECK(max_wheel_torque == 0.0);
    CHECK(moved < 0.001);
    check_lcp(world);
}

// --- Marcha atrás muy despacio (marcha-atras, lote 8; marcha-atras-2, lote 9) -----------------
// N → R en los dos modos, y 1ª → N en automático, con |v| < 14 km/h (kReverseEngageSpeed), hacia
// delante o hacia atrás. Planes: mensajes/marcha-atras-plan.md y marcha-atras-2-plan.md de las
// copias de las tareas.

namespace {

using rally::sim::GearboxInput;
using rally::sim::kReverseEngageSpeed;
using rally::sim::TractionControl;

// Una pulsación de bajar (o de subir) sobre la caja sola, en `mode`, desde `gear`, con |v| =
// `body_kmh` y el giro de la caja `drive_speed` (rad/s). Devuelve la marcha del cambio pedido (la
// misma si no pide ninguno).
int gearbox_press(GearboxMode mode, int gear, double body_kmh, float drive_speed = 0.0f,
                  bool up = false) {
    const CarData& car = reference_car();
    rally::sim::DrivetrainState state;
    rally::sim::drivetrain_reset(car, state);
    state.gear = static_cast<std::int8_t>(gear);
    state.target_gear = state.gear;
    GearboxInput in;
    in.mode = mode;
    in.shift_down = !up;
    in.shift_up = up;
    // En km/h con la misma conversión que la constante (6.0f / 3.6f): así el límite es exacto.
    in.body_speed = static_cast<float>(body_kmh) / 3.6f;
    in.drive_speed = drive_speed;
    rally::sim::update_gearbox(car, in, state);
    return state.target_gear;
}

// |v| del cuerpo en 3D: el mismo módulo que lee la caja (CarController::PreCollide). `speed()` es
// horizontal y no sirve para el umbral.
double body_speed(const SimWorld& world) {
    const rally::sim::BodyVelocity v = world.car_velocity();
    return std::sqrt(static_cast<double>(v.vx) * v.vx + static_cast<double>(v.vy) * v.vy +
                     static_cast<double>(v.vz) * v.vz);
}

// Deja rodar con `hold` hasta que |v| baje de `target` (m/s). Devuelve el ω_e máximo de los
// últimos 0,5 s (rad/s), o −1 si no llega en 30 s.
double roll_below(SimWorld& world, double target, const SimInput& hold) {
    std::vector<double> omega;
    while (body_speed(world) >= target) {
        if (static_cast<int>(omega.size()) > 30 * kStepsPerSecond) {
            return -1.0;
        }
        world.step(hold);
        omega.push_back(world.car_controller().drivetrain().engine_omega);
    }
    const std::size_t window = kStepsPerSecond / 2;
    const std::size_t from = omega.size() > window ? omega.size() - window : 0;
    double peak = world.car_controller().drivetrain().engine_omega;
    for (std::size_t i = from; i < omega.size(); ++i) {
        peak = std::max(peak, omega[i]);
    }
    return peak;
}

// Giro de la caja (rad/s) de las ruedas del de referencia a `kmh` (con signo).
float drive_at(double kmh) { return static_cast<float>(kmh * kKmh / reference_car().wheel_radius); }

} // namespace

TEST_CASE("drivetrain: N to R engages below 14 km/h and not above in both modes") {
    REQUIRE(kReverseEngageSpeed == doctest::Approx(14.0 / 3.6));
    for (const GearboxMode mode : {GearboxMode::Automatic, GearboxMode::Sequential}) {
        INFO("modo ", std::string(mode == GearboxMode::Automatic ? "automático" : "secuencial"));
        // El sentido no cuenta: rodando hacia delante, hacia atrás o parado.
        for (const double dir : {0.0, 1.0, -1.0}) {
            INFO("sentido ", dir);
            CHECK(gearbox_press(mode, rally::sim::kNeutralGear, 13.9, drive_at(dir * 13.9)) ==
                  rally::sim::kReverseGear);
            CHECK(gearbox_press(mode, rally::sim::kNeutralGear, 14.1, drive_at(dir * 14.1)) ==
                  rally::sim::kNeutralGear);
            // Entre el umbral de antes y el nuevo, también.
            CHECK(gearbox_press(mode, rally::sim::kNeutralGear, 10.0, drive_at(dir * 10.0)) ==
                  rally::sim::kReverseGear);
        }
        CHECK(gearbox_press(mode, rally::sim::kNeutralGear, 1.0) == rally::sim::kReverseGear);
        // En el límite, no: la comparación es estricta, como la de antes.
        CHECK(gearbox_press(mode, rally::sim::kNeutralGear, 14.0) == rally::sim::kNeutralGear);
        // R → N sigue sin límite.
        CHECK(gearbox_press(mode, rally::sim::kReverseGear, 30.0, drive_at(-30.0), true) ==
              rally::sim::kNeutralGear);
    }
}

TEST_CASE("drivetrain: the automatic goes from first to N below 14 km/h and not above") {
    CHECK(gearbox_press(GearboxMode::Automatic, 1, 13.9, drive_at(13.9)) ==
          rally::sim::kNeutralGear);
    CHECK(gearbox_press(GearboxMode::Automatic, 1, 14.1, drive_at(14.1)) == 1);
    CHECK(gearbox_press(GearboxMode::Automatic, 1, 14.0, drive_at(14.0)) == 1);
    // Rodando hacia atrás en 1ª, igual: cuenta el módulo.
    CHECK(gearbox_press(GearboxMode::Automatic, 1, 13.9, drive_at(-13.9)) ==
          rally::sim::kNeutralGear);
    CHECK(gearbox_press(GearboxMode::Automatic, 1, 14.1, drive_at(-14.1)) == 1);
}

TEST_CASE("drivetrain: the sequential goes from first to N at any speed and a default input is "
          "moving") {
    CHECK(gearbox_press(GearboxMode::Sequential, 1, 100.0, drive_at(100.0)) ==
          rally::sim::kNeutralGear);
    CHECK(gearbox_press(GearboxMode::Sequential, 1, 14.1, drive_at(14.1)) ==
          rally::sim::kNeutralGear);
    // Un GearboxInput por defecto es «en marcha»: ni N → R ni, en automático, 1ª → N.
    const CarData& car = reference_car();
    for (const GearboxMode mode : {GearboxMode::Automatic, GearboxMode::Sequential}) {
        rally::sim::DrivetrainState state;
        rally::sim::drivetrain_reset(car, state);
        state.gear = rally::sim::kNeutralGear;
        state.target_gear = state.gear;
        GearboxInput in;
        in.mode = mode;
        in.shift_down = true;
        rally::sim::update_gearbox(car, in, state);
        CHECK(state.target_gear == rally::sim::kNeutralGear);
    }
    rally::sim::DrivetrainState state;
    rally::sim::drivetrain_reset(car, state);
    GearboxInput in;
    in.shift_down = true;
    rally::sim::update_gearbox(car, in, state);
    CHECK(state.target_gear == 1);
}

TEST_CASE("drivetrain: rolling in neutral, shifting down gives reverse below 14 km/h and not "
          "above, forwards and backwards") {
    const rally::sim::JoltRuntime runtime;
    for (const GearboxMode mode : {GearboxMode::Automatic, GearboxMode::Sequential}) {
        for (const double dir : {1.0, -1.0}) {
            for (const double kmh : {13.9, 14.1}) {
                INFO("modo ",
                     std::string(mode == GearboxMode::Automatic ? "automático" : "secuencial"),
                     ", ", std::string(dir > 0.0 ? "hacia delante" : "hacia atrás"), ", ", kmh,
                     " km/h");
                // Sale más rápido y rueda hasta cruzar el valor: el asentamiento de la salida mete
                // velocidad vertical en |v| (revisión de la tarea, cambio 2).
                SimWorld world;
                world.build(drive_world(Surface::Asphalt, dir * 15.0 * kKmh,
                                        rally::sim::kNeutralGear, mode));
                world.seal();
                REQUIRE(roll_below(world, kmh * kKmh, SimInput{}) >= 0.0);
                // El |v| que lee la caja en el paso en que se pulsa (el del final del anterior).
                const double v = body_speed(world);
                MESSAGE("pulsa a ", v / kKmh, " km/h");
                REQUIRE(std::abs(v / kKmh - kmh) <= 0.05);
                CHECK(forward_speed(world) * dir > 0.0);
                press(world, rally::sim::kButtonShiftDown);
                CHECK(world.car_controller().gear() ==
                      (kmh < 14.0 ? rally::sim::kReverseGear : rally::sim::kNeutralGear));
                check_lcp(world);
            }
        }
    }
    // En automático, de 1ª a N con el coche entero, igual (rodando en 1ª sin gas).
    for (const double dir : {1.0, -1.0}) {
        for (const double kmh : {13.9, 14.1}) {
            INFO("1ª, automático, ", std::string(dir > 0.0 ? "hacia delante" : "hacia atrás"), ", ",
                 kmh, " km/h");
            SimWorld world;
            world.build(drive_world(Surface::Asphalt, dir * 15.0 * kKmh, 1));
            world.seal();
            REQUIRE(roll_below(world, kmh * kKmh, SimInput{}) >= 0.0);
            const double v = body_speed(world);
            MESSAGE("1ª: pulsa a ", v / kKmh, " km/h");
            REQUIRE(std::abs(v / kKmh - kmh) <= 0.05);
            REQUIRE(world.car_controller().gear() == 1);
            press(world, rally::sim::kButtonShiftDown);
            CHECK(world.car_controller().gear() == (kmh < 14.0 ? rally::sim::kNeutralGear : 1));
            check_lcp(world);
        }
    }
}

namespace {

enum class ReverseGas : std::uint8_t {
    Zero,      // acelerador 0 todo el rato
    FromPress, // a fondo desde el paso en que se pulsa (el motor al ralentí al entrar R)
    Held,      // a fondo desde la salida, al menos 0,5 s en N antes de pulsar (el motor arriba)
};

struct ReverseCase {
    const char* car = nullptr; // de data/cars; nullptr: el de referencia
    Surface surface = Surface::Asphalt;
    double kmh = 5.9; // con signo: > 0 rodando hacia delante; 0: parado (la caja de antes)
    GearboxMode mode = GearboxMode::Automatic;
    TractionControl traction = TractionControl::Off;
    ReverseGas gas = ReverseGas::Zero;
    // Cambio 5a de la revisión: secuencial, de 1ª a N con gas a 15 km/h (el embrague sigue cerrado
    // en N) y frenando hasta el valor con el gas pisado.
    bool closed_clutch = false;
    // marcha-atras-2: 1ª desde N (subir) en lugar de R desde N (bajar); se mide igual, con el
    // sentido de la marcha (hacia delante en 1ª).
    bool first_gear = false;
    // Segundos simulados como mucho desde que se pulsa (revisión de marcha-atras-2, cambio 8: con
    // gas 0 desde 13,9 km/h en asfalto no se para en 15 s).
    int seconds = 15;
    // Diagnóstico: la pasada sigue hasta 3 m/s en el sentido de la marcha (o hasta `seconds`).
    bool until_going = false;
    // Diagnóstico (marcha-atras-2, parte 1): registro paso a paso desde que se pulsa, en CSV.
    std::string* trace = nullptr;
    // manejo-medida: los casos de 13,9 km/h del diagnóstico son nuevos y solo informan. La premisa
    // de marcha-atras-2 «ninguna rueda se levanta» (sus casos de R) va en el mensaje (carga
    // mínima) y la cuenta el diagnóstico, sin comprobarla.
    bool load_reported = false;
};

struct ReverseResult {
    bool engaged = false;
    bool nan = false;
    double press_kmh = 0.0;         // |v| al pulsar
    double omega_before = 0.0;      // ω_e máximo de los 0,5 s antes de pulsar (rad/s)
    double min_omega = 1e9;         // desde que se pulsa (rad/s)
    double max_omega_reverse = 0.0; // desde que entra R (rad/s)
    double peak_clutch = 0.0;       // |clutch_torque| máximo desde que se pulsa (N·m)
    double stop_time = -1.0;        // s desde que se pulsa hasta v adelante ≤ 0,01 m/s
    double back_time = -1.0;        // s hasta v adelante < −0,5 m/s
    double going_time = -1.0;       // s hasta 3 m/s en el sentido de la marcha
    // Pasos con una motriz que desliza más de 1 m/s y cuya F_x media del paso es menos del 10 %
    // de la «pura» (la firma del ciclo de dos subpasos del neumático, marcha-atras-2).
    int null_force_steps = 0;
    // manejo-medida (premisa 1; diagnostico-manejo §6): pasos con una rueda (las cuatro son
    // motrices) con el módulo √(F_x² + F_y²) por debajo del 50 % del de la pura √(F_x,pura² +
    // F_y,pura²), |s_x| > 1 m/s y el módulo de la pura ≥ 300 N.
    int null_module_steps = 0;
    // manejo-1 (revisión del plan, cambio 1): los de null_force_steps con el coche contra la marcha
    // (d·v_adelante < −0,1 m/s, la condición del control) y las veces que d·v_adelante cruza
    // −0,1 m/s (revisión de la tarea, cambio 4).
    int null_force_against = 0;
    int crossings = 0;
    // marcha-atras-2, parte 3 (revisión, cambio 9): deceleración máxima mientras va en contra de
    // la marcha, hasta pararse (media de 0,1 s de Δv/Δt), deceleración media (|v| al pulsar /
    // tiempo hasta pararse), energía disipada en el embrague (Σ |τ_c·Δω|·dt) hasta
    // pararse y en toda la pasada, y la carga mínima de las cuatro ruedas hasta ir hacia atrás (0
    // si alguna se levanta).
    double max_push = 0.0;           // m/s²
    double mean_decel = 0.0;         // m/s²
    double mean_decel_engaged = 0.0; // m/s², desde que entra la marcha (sin el cambio)
    double clutch_energy_stop = 0.0; // J
    double clutch_energy = 0.0;      // J
    double min_load = 1e9;           // N
    double min_forward = 1e9;        // m/s
    double max_forward = -1e9;       // m/s
    double max_cut = 0.0;            // par que quita el control de tracción en R (N·m)
    double mean_cut = 0.0;
    double seconds = 0.0;         // simulados desde que se pulsa
    double max_omega_early = 0.0; // ω_e máximo en los 0,5 s después de entrar R (rad/s)
    double max_omega_time = -1.0; // s desde que se pulsa hasta el ω_e máximo en R
    double end_forward = 0.0;     // v adelante al final (m/s)
    rally::sim::ClutchMode clutch_at_press = rally::sim::ClutchMode::Launch;
    rally::sim::ClutchMode clutch_in_reverse = rally::sim::ClutchMode::Launch;
};

bool finite_world(const SimWorld& world) {
    const rally::sim::BodyPose p = world.car_pose();
    const rally::sim::BodyVelocity v = world.car_velocity();
    const DrivetrainOutput& d = world.car_controller().drivetrain();
    for (const double x :
         {static_cast<double>(p.x), static_cast<double>(p.y), static_cast<double>(p.z),
          static_cast<double>(p.qx), static_cast<double>(p.qy), static_cast<double>(p.qz),
          static_cast<double>(p.qw)}) {
        if (!std::isfinite(x)) {
            return false;
        }
    }
    for (const float x : {v.vx, v.vy, v.vz, v.wx, v.wy, v.wz, d.engine_omega, d.clutch_torque}) {
        if (!std::isfinite(x)) {
            return false;
        }
    }
    return true;
}

ReverseResult reverse_run(const ReverseCase& c) {
    const CarData& car = c.car != nullptr ? data_car(c.car) : reference_car();
    const double dir = c.kmh >= 0.0 ? 1.0 : -1.0;
    // Sentido de la marcha que se engrana y si el coche va en contra de ella.
    const double gear_sense = c.first_gear ? 1.0 : -1.0;
    const bool against = c.kmh == 0.0 || dir * gear_sense < 0.0;
    const int wanted = c.first_gear ? 1 : rally::sim::kReverseGear;
    const double target = c.kmh == 0.0 ? 0.5 * kKmh : std::abs(c.kmh) * kKmh;
    const double spawn = c.kmh == 0.0 ? 0.0 : dir * (target + 1.1 * kKmh);
    const bool held = c.gas == ReverseGas::Held || c.closed_clutch;
    const SimInput hold = input(held ? 1.0 : 0.0);
    WorldDesc desc =
        c.closed_clutch
            ? drive_world(c.surface, std::max(15.0, std::abs(c.kmh) + 7.0) * kKmh, 1,
                          GearboxMode::Sequential, 600.0, car)
            : drive_world(c.surface, spawn, rally::sim::kNeutralGear, c.mode, 600.0, car);
    desc.aids.traction = c.traction;
    SimWorld world;
    world.build(desc);
    world.seal();
    if (c.closed_clutch) {
        press(world, rally::sim::kButtonShiftDown, hold);
        REQUIRE(world.car_controller().gear() == rally::sim::kNeutralGear);
        int guard = 0;
        while (body_speed(world) > target + 1.0 * kKmh && guard++ < 30 * kStepsPerSecond) {
            world.step(input(1.0, 0.5));
        }
    }
    if (held && c.kmh == 0.0) {
        run(world, hold, kStepsPerSecond); // parado, el motor arriba antes de pulsar
    }
    ReverseResult r;
    // Últimas 0,1 s de v adelante, para el empuje (sin reservas en el bucle).
    constexpr int kPushWindow = kStepsPerSecond / 10;
    std::array<double, kPushWindow> recent{};
    r.omega_before = roll_below(world, target, hold);
    REQUIRE(r.omega_before >= 0.0);
    const double press_forward = forward_speed(world);
    r.press_kmh = body_speed(world) / kKmh;
    r.clutch_at_press = world.car_controller().drivetrain().clutch;
    const double gas = c.gas == ReverseGas::Zero && !c.closed_clutch ? 0.0 : 1.0;
    const SimInput drive = input(gas);
    SimInput first = drive;
    first.buttons = c.first_gear ? rally::sim::kButtonShiftUp : rally::sim::kButtonShiftDown;
    double cut_sum = 0.0;
    int reverse_steps = 0;
    int engaged_step = -1;
    double engaged_forward = 0.0;
    int end_step = c.seconds * kStepsPerSecond;
    bool was_against = gear_sense * press_forward < -0.1;
    for (int step = 0; step < end_step; ++step) {
        world.step(step == 0 ? first : drive);
        const DrivetrainOutput& d = world.car_controller().drivetrain();
        const double t = static_cast<double>(step + 1) / kStepsPerSecond;
        r.nan = r.nan || !finite_world(world);
        r.min_omega = std::min(r.min_omega, static_cast<double>(d.engine_omega));
        r.peak_clutch = std::max(r.peak_clutch, std::abs(static_cast<double>(d.clutch_torque)));
        const double fwd = forward_speed(world);
        r.min_forward = std::min(r.min_forward, fwd);
        r.max_forward = std::max(r.max_forward, fwd);
        const std::size_t slot = static_cast<std::size_t>(step % kPushWindow);
        // Solo hasta pararse: después, la marcha acelera el coche en su sentido (revisión del plan
        // de marcha-atras-2, cambio 1).
        if (step >= kPushWindow && against && gear_sense * fwd < -0.01) {
            r.max_push = std::max(r.max_push, gear_sense * (fwd - recent[slot]) * 10.0);
        }
        recent[slot] = fwd;
        const double clutch_power =
            std::abs(static_cast<double>(d.clutch_torque) * static_cast<double>(d.clutch_slip));
        r.clutch_energy += clutch_power / kStepsPerSecond;
        if (r.stop_time < 0.0) {
            r.clutch_energy_stop += clutch_power / kStepsPerSecond;
        }
        // Carga: desde el segundo paso (el primero tras construir el mundo parado no tiene la del
        // anterior) hasta ir hacia atrás. Después, a fondo en R hacia atrás, el coche acaba
        // saliéndose de la losa por detrás.
        if (against && step > 0 && r.back_time < 0.0) {
            for (int i = 0; i < kWheelCount; ++i) {
                const rally::sim::WheelOutput& w = world.car_controller().wheel(i);
                r.min_load = std::min(r.min_load, w.contact ? static_cast<double>(w.load) : 0.0);
            }
        }
        if (world.car_controller().gear() == wanted) {
            if (!r.engaged) {
                r.clutch_in_reverse = d.clutch;
                engaged_step = step;
                engaged_forward = fwd;
            }
            r.engaged = true;
            if (d.engine_omega > r.max_omega_reverse) {
                r.max_omega_reverse = d.engine_omega;
                r.max_omega_time = t;
            }
            if (step - engaged_step < kStepsPerSecond / 2) {
                r.max_omega_early =
                    std::max(r.max_omega_early, static_cast<double>(d.engine_omega));
            }
            r.max_cut = std::max(r.max_cut, static_cast<double>(d.traction_torque_cut));
            cut_sum += d.traction_torque_cut;
            ++reverse_steps;
        }
        if (against && r.stop_time < 0.0 && gear_sense * fwd >= -0.01) {
            r.stop_time = t;
        }
        if (against && r.back_time < 0.0 && gear_sense * fwd > 0.5) {
            r.back_time = t;
        }
        if (r.going_time < 0.0 && gear_sense * fwd > 3.0) {
            r.going_time = t;
        }
        const bool against_now = gear_sense * fwd < -0.1;
        if (against_now != was_against) {
            ++r.crossings;
        }
        was_against = against_now;
        for (int i = 0; i < kWheelCount; ++i) {
            const rally::sim::WheelOutput& w = world.car_controller().wheel(i);
            if (w.contact && std::abs(w.slip_x) > 1.0f &&
                std::abs(w.fx) < 0.1f * std::abs(w.fx_pure)) {
                ++r.null_force_steps;
                if (against_now) {
                    ++r.null_force_against;
                }
                break;
            }
        }
        for (int i = 0; i < kWheelCount; ++i) {
            const rally::sim::WheelOutput& w = world.car_controller().wheel(i);
            const double pure =
                std::hypot(static_cast<double>(w.fx_pure), static_cast<double>(w.fy_pure));
            const double force = std::hypot(static_cast<double>(w.fx), static_cast<double>(w.fy));
            if (w.contact && std::abs(w.slip_x) > 1.0f && pure >= 300.0 && force < 0.5 * pure) {
                ++r.null_module_steps;
                break;
            }
        }
        // Cada pasada acaba en cuanto tiene su medida (revisión del plan, cambio 7).
        if (!against) {
            end_step = std::min(end_step, 3 * kStepsPerSecond);
        } else if (gas == 0.0 && r.stop_time >= 0.0 && body_speed(world) < 0.01) {
            end_step = std::min(end_step, step + 1 + kStepsPerSecond);
        } else if (c.until_going ? r.going_time >= 0.0 : r.back_time >= 0.0) {
            end_step = std::min(end_step, step + 1 + kStepsPerSecond);
        }
        r.seconds = t;
        r.end_forward = fwd;
        if (c.trace != nullptr) {
            const rally::sim::CarController& cc = world.car_controller();
            char row[160];
            std::snprintf(row, sizeof(row), "%.5f,%.4f,%d,%d,%.1f,%.2f,%.2f,%.3f", t, fwd,
                          cc.gear(), d.clutch == rally::sim::ClutchMode::Closed ? 1 : 0,
                          d.engine_omega / kRpm, d.clutch_torque, d.traction_torque_cut,
                          d.throttle);
            *c.trace += row;
            for (const float q : d.traction_q) {
                std::snprintf(row, sizeof(row), ",%.3f", q);
                *c.trace += row;
            }
            for (int i = 0; i < kWheelCount; ++i) {
                const rally::sim::WheelOutput& w = cc.wheel(i);
                std::snprintf(row, sizeof(row), ",%.4f,%.3f,%.1f,%.1f,%.6f,%.0f,%.1f,%.6f,%d",
                              w.slip_x, w.omega, w.fx, w.fx_pure, w.u, w.load, w.fy, w.w,
                              w.locked ? 1 : 0);
                *c.trace += row;
            }
            *c.trace += '\n';
        }
    }
    r.mean_cut = reverse_steps > 0 ? cut_sum / reverse_steps : 0.0;
    r.mean_decel = r.stop_time > 0.0 ? std::abs(press_forward) / r.stop_time : 0.0;
    const double engaged_time = static_cast<double>(engaged_step + 1) / kStepsPerSecond;
    r.mean_decel_engaged = r.stop_time > engaged_time && engaged_step >= 0
                               ? std::abs(engaged_forward) / (r.stop_time - engaged_time)
                               : 0.0;
    check_lcp(world);

    const char* gas_name = c.closed_clutch                  ? "a fondo, embrague cerrado (5a)"
                           : c.gas == ReverseGas::Zero      ? "0"
                           : c.gas == ReverseGas::FromPress ? "a fondo desde que se pulsa (i)"
                                                            : "a fondo mantenido en N (ii)";
    const char* traction = c.traction == TractionControl::Off   ? "apagado"
                           : c.traction == TractionControl::Low ? "bajo"
                                                                : "alto";
    const auto clutch_name = [](rally::sim::ClutchMode m) {
        return m == rally::sim::ClutchMode::Closed ? "cerrado" : "en arranque";
    };
    const std::string car_name = c.car != nullptr ? c.car : "referencia";
    const std::string surface = c.surface == Surface::Asphalt ? "asfalto" : "grava";
    const std::string mode =
        c.mode == GearboxMode::Automatic && !c.closed_clutch ? "automático" : "secuencial";
    const std::string sense = c.kmh == 0.0 ? "parado" : dir > 0.0 ? "hacia delante" : "hacia atrás";
    MESSAGE(car_name, ", ", surface, ", ", mode, ", ", std::string(c.first_gear ? "1ª" : "R"),
            ", control de tracción ", std::string(traction), ", gas ", std::string(gas_name),
            ": pulsa a ", r.press_kmh, " km/h ", sense, " (embrague ",
            std::string(clutch_name(r.clutch_at_press)), "; al entrar R, ",
            std::string(clutch_name(r.clutch_in_reverse)), "); ω_e antes ", r.omega_before / kRpm,
            " rpm, mín. ", r.min_omega / kRpm, " rpm, máx. en R ", r.max_omega_reverse / kRpm,
            " rpm a los ", r.max_omega_time, " s (en los 0,5 s primeros, ",
            r.max_omega_early / kRpm, "; limitador ", car.limiter_speed / kRpm,
            "); par del embrague máx. ", r.peak_clutch, " de ", car.clutch_capacity,
            " N·m; parado a los ", r.stop_time, " s, hacia atrás (−0,5 m/s) a los ", r.back_time,
            " s; v adelante mín. ", r.min_forward, " m/s, al final ", r.end_forward,
            " m/s; corte del control máx. ", r.max_cut, " N·m, medio ", r.mean_cut, " N·m; ",
            r.seconds, " s simulados");
    MESSAGE("  deceleración máx. ", r.max_push, " m/s², media ", r.mean_decel,
            " m/s² (desde que entra la marcha, ", r.mean_decel_engaged,
            "); energía en el embrague ", r.clutch_energy_stop, " J hasta pararse, ",
            r.clutch_energy, " J en total; carga mínima ", r.min_load, " N");

    // Premisas (revisión de la tarea, cambio 4, y del plan, cambio 4).
    CHECK(r.engaged);
    // marcha-atras-2: ninguna rueda se levanta mientras la marcha frena el coche.
    if (against && !c.load_reported) {
        CHECK(r.min_load > 0.0);
    }
    CHECK_FALSE(r.nan);
    CHECK(r.min_omega > 0.0);
    CHECK(r.peak_clutch <= car.clutch_capacity * (1.0 + 1e-4));
    // Nunca por encima del limitador (el corte llega a 0 en limiter_speed).
    CHECK(r.max_omega_reverse <= car.limiter_speed * (1.0 + 1e-4));
    if (held) {
        // El motor ya estaba arriba: engranar R solo lo puede bajar.
        CHECK(r.max_omega_reverse <= r.omega_before * (1.0 + 1e-4));
    }
    if (against && gas == 0.0) {
        // Al ralentí el embrague en arranque no muerde: rueda como en N y no va hacia atrás.
        CHECK(r.stop_time >= 0.0);
        CHECK((c.first_gear ? -r.max_forward : r.min_forward) > -0.05);
    }
    return r;
}

constexpr std::array<const char*, 5> kReverseCars = {
    nullptr, "mid_awd_turbo", "front_awd_turbo_5cyl", "front_rwd_na", "front_awd_turbo_groupa"};

} // namespace

TEST_CASE("drivetrain: engaging reverse rolling forwards below 14 km/h keeps the engine sane and "
          "the clutch slips") {
    const rally::sim::JoltRuntime runtime;
    for (const char* car : kReverseCars) {
        for (const double kmh : {5.9, 10.0, 13.9}) {
            for (const ReverseGas gas :
                 {ReverseGas::Zero, ReverseGas::FromPress, ReverseGas::Held}) {
                ReverseCase c;
                c.car = car;
                c.gas = gas;
                c.kmh = kmh;
                // Con gas 0 en asfalto, desde 10 y 13,9 km/h tarda unos 19,5 y 27 s en pararse
                // (revisión de marcha-atras-2, cambio 8, y del plan, cambio 4).
                c.seconds = 35;
                const ReverseResult r = reverse_run(c);
                if (gas != ReverseGas::Zero) {
                    // Con gas, el embrague patina, frena el coche y lo lleva hacia atrás.
                    CHECK(r.back_time > 0.0);
                }
            }
        }
        // La referencia de hoy: R desde parado, a fondo desde que se pulsa.
        ReverseCase c;
        c.car = car;
        c.kmh = 0.0;
        c.gas = ReverseGas::FromPress;
        CHECK(reverse_run(c).back_time > 0.0);
    }
    // El de referencia: secuencial (gas mantenido), grava, control de tracción alto y a 1,9 km/h.
    ReverseCase c;
    c.mode = GearboxMode::Sequential;
    c.gas = ReverseGas::Held;
    reverse_run(c);
    c.kmh = 13.9;
    reverse_run(c);
    c = ReverseCase{};
    c.surface = Surface::Gravel;
    reverse_run(c);
    c.gas = ReverseGas::FromPress;
    reverse_run(c);
    // Con el control de tracción alto solo se comprueban las premisas: la rueda puede quedarse
    // atrapada (marcha-atras-2, parte 1; se arregla en la 2.10).
    for (const ReverseGas gas : {ReverseGas::FromPress, ReverseGas::Held}) {
        for (const double kmh : {5.9, 1.9, 0.0}) {
            c = ReverseCase{};
            c.traction = TractionControl::High;
            c.gas = gas;
            c.kmh = kmh;
            reverse_run(c);
        }
    }
    c = ReverseCase{};
    c.kmh = 1.9;
    c.gas = ReverseGas::Held;
    reverse_run(c);
}

TEST_CASE("drivetrain: engaging reverse rolling backwards below 14 km/h stays below the limiter") {
    const rally::sim::JoltRuntime runtime;
    for (const char* car : kReverseCars) {
        for (const double kmh : {5.9, 10.0, 13.9}) {
            for (const ReverseGas gas :
                 {ReverseGas::Zero, ReverseGas::FromPress, ReverseGas::Held}) {
                ReverseCase c;
                c.car = car;
                c.gas = gas;
                c.kmh = -kmh;
                reverse_run(c);
            }
        }
    }
}

TEST_CASE("drivetrain: engaging reverse with the clutch still closed stays sane at 1.9, 5.9 and "
          "13.9 km/h") {
    const rally::sim::JoltRuntime runtime;
    // A 13,9 km/h sale a 20,9 (|v| + 7) para que el embrague siga cerrado al frenar hasta 14,9
    // (revisión de marcha-atras-2, cambio 8).
    for (const double kmh : {1.9, 5.9, 13.9}) {
        ReverseCase c;
        c.kmh = kmh;
        c.closed_clutch = true;
        const ReverseResult r = reverse_run(c);
        CHECK(r.clutch_at_press == rally::sim::ClutchMode::Closed);
    }
}

namespace {

// Referencias de la parada de la parte 3 de marcha-atras-2 (revisión de la tarea, cambio 9), con
// el control de tracción apagado. brake_stop y launch de test_aids.cpp no sirven: salen a 100 km/h,
// no miden la deceleración ni la energía del embrague y son de otro archivo.
struct BrakeReference {
    double max_decel = 0.0;  // m/s², media de 0,1 s hasta pararse
    double mean_decel = 0.0; // m/s²
    double stop_time = -1.0; // s
};

// Frenada a fondo en N desde `kmh`, con o sin ABS.
BrakeReference brake_reference(const CarData& car, Surface surface, double kmh, bool abs) {
    WorldDesc desc = drive_world(surface, (kmh + 1.1) * kKmh, rally::sim::kNeutralGear,
                                 GearboxMode::Automatic, 600.0, car);
    desc.aids.abs = abs;
    SimWorld world;
    world.build(desc);
    world.seal();
    REQUIRE(roll_below(world, kmh * kKmh, SimInput{}) >= 0.0);
    const double v0 = forward_speed(world);
    constexpr int kWindow = kStepsPerSecond / 10;
    std::array<double, kWindow> recent{};
    BrakeReference b;
    for (int step = 0; step < 10 * kStepsPerSecond && b.stop_time < 0.0; ++step) {
        world.step(input(0.0, 1.0));
        const double fwd = forward_speed(world);
        const std::size_t slot = static_cast<std::size_t>(step % kWindow);
        if (fwd <= 0.01) {
            b.stop_time = static_cast<double>(step + 1) / kStepsPerSecond;
        } else if (step >= kWindow) {
            b.max_decel = std::max(b.max_decel, -(fwd - recent[slot]) * 10.0);
        }
        recent[slot] = fwd;
    }
    b.mean_decel = b.stop_time > 0.0 ? v0 / b.stop_time : 0.0;
    return b;
}

struct LaunchReference {
    double time = -1.0;         // s hasta kmh
    double peak_clutch = 0.0;   // N·m
    double clutch_energy = 0.0; // J
};

// Arranque a fondo en 1ª desde parado hasta `kmh`.
LaunchReference launch_reference(Surface surface, double kmh) {
    SimWorld world;
    world.build(drive_world(surface, 0.0, 1));
    world.seal();
    run(world, SimInput{}, kStepsPerSecond / 2); // se asienta
    LaunchReference l;
    for (int step = 0; step < 10 * kStepsPerSecond && l.time < 0.0; ++step) {
        world.step(input(1.0));
        const DrivetrainOutput& d = world.car_controller().drivetrain();
        l.peak_clutch = std::max(l.peak_clutch, std::abs(static_cast<double>(d.clutch_torque)));
        l.clutch_energy +=
            std::abs(static_cast<double>(d.clutch_torque) * static_cast<double>(d.clutch_slip)) /
            kStepsPerSecond;
        if (forward_speed(world) >= kmh * kKmh) {
            l.time = static_cast<double>(step + 1) / kStepsPerSecond;
        }
    }
    return l;
}

} // namespace

// marcha-atras-2, parte 3: engranar R rodando hacia delante a 5,9, 10 y 13,9 km/h con el control
// de tracción apagado. Se informa del tiempo hasta pararse y hasta ir hacia atrás, del pico del
// embrague, de la deceleración y de la energía en el embrague, frente a una frenada a fondo y a un
// arranque a fondo hasta 14 km/h.
// Parada del prompt, con el límite fijado con lo medido: a 13,9 km/h, la deceleración máxima
// (media de 0,1 s, hasta pararse) no pasa de 1,10 × la mayor de las frenadas a fondo en N desde
// 13,9 km/h sin ABS y con ABS, en la misma superficie, y ninguna rueda se levanta. Las dos fuerzas
// las recorta el neumático a D = μ(F_z)·F_z, y con la sensibilidad a la carga Σ μ(F_z)·F_z ≤
// μ_pico·m·g (Σ F_z² ≥ m·g·F_z0); el 10 % cubre que Σ F_z pase de m·g con el cabeceo y la
// diferencia de deslizamiento entre la rueda frenada y la que gira hacia atrás. Con los cinco
// coches en asfalto y el de referencia en grava, con el gas desde que se pulsa y mantenido.
TEST_CASE("drivetrain: engaging reverse at 14 km/h decelerates no harder than full braking") {
    const rally::sim::JoltRuntime runtime;
    std::string table;
    for (const char* car_name : kReverseCars) {
        const CarData& car = car_name != nullptr ? data_car(car_name) : reference_car();
        for (const Surface surface : {Surface::Asphalt, Surface::Gravel}) {
            if (surface == Surface::Gravel && car_name != nullptr) {
                continue;
            }
            const BrakeReference locked = brake_reference(car, surface, 13.9, false);
            const BrakeReference with_abs = brake_reference(car, surface, 13.9, true);
            const double brake_max = std::max(locked.max_decel, with_abs.max_decel);
            const double mu_g = car.tire(surface).mu_peak * 9.81;
            char row[480];
            std::snprintf(row, sizeof(row),
                          "%s, %s: frenada a fondo desde 13,9 km/h sin ABS parado en %.3f s, "
                          "deceleración máx. %.2f m/s², media %.2f; con ABS %.3f s, %.2f, %.2f; "
                          "μ_pico·g %.2f m/s²",
                          car_name != nullptr ? car_name : "referencia",
                          surface == Surface::Asphalt ? "asfalto" : "grava", locked.stop_time,
                          locked.max_decel, locked.mean_decel, with_abs.stop_time,
                          with_abs.max_decel, with_abs.mean_decel, mu_g);
            table += row;
            REQUIRE(locked.stop_time > 0.0);
            REQUIRE(with_abs.stop_time > 0.0);
            if (car_name == nullptr) {
                const LaunchReference launch = launch_reference(surface, 14.0);
                std::snprintf(row, sizeof(row),
                              "; arranque a fondo hasta 14 km/h en %.3f s, embrague máx. %.0f "
                              "N·m, %.0f J",
                              launch.time, launch.peak_clutch, launch.clutch_energy);
                table += row;
                REQUIRE(launch.time > 0.0);
            }
            table += '\n';
            for (const ReverseGas gas : {ReverseGas::FromPress, ReverseGas::Held}) {
                for (const double kmh : {5.9, 10.0, 13.9}) {
                    ReverseCase c;
                    c.car = car_name;
                    c.surface = surface;
                    c.gas = gas;
                    c.kmh = kmh;
                    const ReverseResult r = reverse_run(c);
                    std::snprintf(
                        row, sizeof(row),
                        "  R a %.1f km/h, gas %s: parado en %.3f s, hacia atrás en %.3f s; "
                        "embrague máx. %.0f N·m; deceleración máx. %.2f m/s² (%.2f × la frenada), "
                        "media %.2f (%.2f desde que entra R); energía %.0f J hasta pararse, %.0f J "
                        "en total; carga mín. %.0f N\n",
                        kmh, gas == ReverseGas::Held ? "mantenido" : "desde que se pulsa",
                        r.stop_time, r.back_time, r.peak_clutch, r.max_push, r.max_push / brake_max,
                        r.mean_decel, r.mean_decel_engaged, r.clutch_energy_stop, r.clutch_energy,
                        r.min_load);
                    table += row;
                    CHECK(r.stop_time > 0.0);
                    CHECK(r.back_time > 0.0);
                    if (kmh == 13.9) {
                        CHECK(r.max_push <= 1.10 * brake_max);
                        CHECK(r.min_load > 0.0);
                    }
                }
            }
        }
    }
    MESSAGE("marcha atrás rodando hacia delante, control de tracción apagado:\n", table);
}

namespace {

// Carpeta de RALLY_WRITE_TC_LOG (vacía si no está): el registro paso a paso del diagnóstico.
std::string tc_log_dir() {
    char* dir = nullptr;
    std::size_t size = 0;
    std::string out;
    if (_dupenv_s(&dir, &size, "RALLY_WRITE_TC_LOG") == 0 && dir != nullptr) {
        out = dir;
    }
    std::free(dir);
    return out;
}

void write_tc_log(const std::string& name, const std::string& rows) {
    const std::string dir = tc_log_dir();
    if (dir.empty()) {
        return;
    }
    std::string text = "t,v_forward,gear,clutch_closed,rpm,clutch_torque,cut,throttle,q0,q1,q2,q3";
    for (const char* w : {"fl", "fr", "rl", "rr"}) {
        for (const char* k : {"slip", "omega", "fx", "fx_pure", "u", "load", "fy", "w", "locked"}) {
            text += std::string(",") + k + "_" + w;
        }
    }
    text += '\n';
    text += rows;
    std::string error;
    REQUIRE(rally::io::write_file(dir + "/" + name + ".csv", text, error));
}

} // namespace

// marcha-atras-2, parte 1 (diagnóstico, solo se informa): R engranada rodando hacia delante y 1ª
// rodando hacia atrás, a 1,9, 5,9 y 13,9 km/h, y desde parado, con el gas a fondo mantenido en N
// (y a 13,9 km/h también desde que se pulsa), con el control apagado, en bajo y en alto. Por caso:
// tiempo hasta 0,5 y hasta 3 m/s en el sentido de la marcha y pasos con la fuerza media nula (por
// F_x y, desde manejo-medida, por el módulo). Con RALLY_WRITE_TC_LOG=<carpeta>, el registro paso a
// paso de los casos a 5,9 km/h en CSV.
// manejo-medida (lote 10, premisa 1): el tiempo hasta 0,5 m/s, frente al del control apagado del
// mismo caso; el de 3 m/s, frente al del mismo control desde parado (revisión de la tarea, cambio
// 4).
// manejo-1 (lote 10; mensajes/lote-10/manejo-1-respuesta.md §2): con la carcasa amortiguada solo
// en adherencia y sin recorte (tire.h) y el control sin corte contra la marcha (B), se comprueban
// los criterios 1, 2, 4 y 5 (revisión de la tarea, cambio 3):
// 1. con el control bajo y alto, 3 m/s en el sentido de la marcha en menos de 2,0 s;
// 2. contra la marcha (1,9 a 13,9 km/h), hasta 0,5 m/s el bajo tarda lo mismo que el apagado
//    ±20 %;
// 4. como mucho 1 paso nulo (por F_x) por pasada con el control encendido contra la marcha a 5,9 y
//    13,9 km/h;
// 5. ninguna rueda a 0 N.
TEST_CASE("drivetrain: traction control engaging against the motion at low speed has no trap and "
          "the time of off") {
    const rally::sim::JoltRuntime runtime;
    std::string table;
    constexpr std::array kControls = {TractionControl::Off, TractionControl::Low,
                                      TractionControl::High};
    const auto percent = [](double value, double reference) {
        return value > 0.0 && reference > 0.0 ? 100.0 * (value / reference - 1.0) : 0.0;
    };
    for (const Surface surface : {Surface::Asphalt, Surface::Gravel}) {
        for (const bool first : {false, true}) {
            // Desde parado primero: es la referencia de 3 m/s de los demás.
            std::array<double, 3> from_rest{};
            for (const double kmh : {0.0, 1.9, 5.9, 13.9}) {
                for (const ReverseGas gas : {ReverseGas::Held, ReverseGas::FromPress}) {
                    if (gas == ReverseGas::FromPress && kmh != 13.9) {
                        continue;
                    }
                    char row[240];
                    std::snprintf(
                        row, sizeof(row), "%s, %s, %.1f km/h, gas %s:",
                        surface == Surface::Asphalt ? "asfalto" : "grava",
                        first ? (kmh > 0.0 ? "1ª rodando hacia atrás" : "1ª desde parado")
                              : (kmh > 0.0 ? "R rodando hacia delante" : "R desde parado"),
                        kmh, gas == ReverseGas::Held ? "mantenido" : "desde que se pulsa");
                    table += row;
                    double off_back = -1.0;
                    for (std::size_t k = 0; k < kControls.size(); ++k) {
                        const TractionControl t = kControls[k];
                        std::string rows;
                        ReverseCase c;
                        c.traction = t;
                        c.surface = surface;
                        c.gas = gas;
                        c.kmh = first && kmh > 0.0 ? -kmh : kmh;
                        c.first_gear = first;
                        c.until_going = true;
                        c.trace = kmh == 5.9 ? &rows : nullptr;
                        c.load_reported = kmh == 13.9;
                        const ReverseResult r = reverse_run(c);
                        if (kmh == 0.0) {
                            from_rest[k] = r.going_time;
                        }
                        if (t == TractionControl::Off) {
                            off_back = r.back_time;
                        }
                        const char* name = t == TractionControl::Off   ? "apagado"
                                           : t == TractionControl::Low ? "bajo"
                                                                       : "alto";
                        std::snprintf(
                            row, sizeof(row),
                            " %s %.3f / %.3f s (%+.0f %% / %+.0f %%; %d pasos nulos, %d "
                            "contra la marcha, %d por el módulo; %d cruces de −0,1 m/s; "
                            "carga mín. %.0f N);",
                            name, r.back_time, r.going_time, percent(r.back_time, off_back),
                            percent(r.going_time, from_rest[k]), r.null_force_steps,
                            r.null_force_against, r.null_module_steps, r.crossings, r.min_load);
                        table += row;
                        INFO(row);
                        CHECK(r.going_time > 0.0);
                        CHECK(r.min_load > 0.0); // criterio 5
                        if (t != TractionControl::Off) {
                            CHECK(r.going_time < 2.0); // criterio 1
                            if (kmh >= 5.9) {
                                CHECK(r.null_force_steps <= 1); // criterio 4
                            }
                        }
                        if (t == TractionControl::Low && kmh > 0.0) {
                            // Criterio 2.
                            CHECK(r.back_time > 0.0);
                            CHECK(std::abs(r.back_time / off_back - 1.0) <= 0.20);
                        }
                        if (c.trace != nullptr) {
                            write_tc_log(
                                std::string(first ? "first_back_" : "r_fwd_") +
                                    (surface == Surface::Asphalt ? "asphalt_" : "gravel_") +
                                    (t == TractionControl::Off   ? "off"
                                     : t == TractionControl::Low ? "low"
                                                                 : "high"),
                                rows);
                        }
                    }
                    table += '\n';
                }
            }
        }
    }
    MESSAGE(
        "control de tracción contra la marcha; por control: segundos hasta 0,5 / 3 m/s en el "
        "sentido de la marcha (−1: no llega), en % frente al apagado del mismo caso (0,5 m/s) y "
        "frente al mismo control desde parado (3 m/s), y pasos con la F_x media de una motriz "
        "por debajo del 10 % de la pura deslizando > 1 m/s (todos y contra la marcha) y con el "
        "módulo por debajo del 50 % del de la pura (≥ 300 N) deslizando > 1 m/s:\n",
        table);
}

namespace {

// manejo-medida (lote 10), premisa 2: el embrague vuelve a «arranque» rodando cuando el motor baja
// de open_rpm (diagnostico-manejo §5.2, causa 4). Caja secuencial, grava, en línea recta.
enum class ClutchEvent : std::uint8_t {
    Handbrake1s,       // freno de mano 1 s con el gas a 0 (el guion del prompt)
    HandbrakeToLaunch, // freno de mano con el gas a 0 hasta que el motor baja de open_rpm (4 s como
                       // mucho)
    Brake,             // freno a fondo sin ABS hasta `brake_kmh`
    BrakeLock,         // freno a fondo sin ABS 0,5 s: las ruedas se bloquean rodando deprisa
    Spun, // trompo: hacia atrás con la marcha puesta, freno de mano y gas a fondo 0,25 s y suelta
};

struct ClutchRun {
    double event_seconds = 0.0; // del freno de mano o del freno
    double release_kmh = 0.0;   // v adelante al soltar
    double release_rpm = 0.0;
    bool launch_at_release = false; // el embrague estaba en «arranque» al soltar
    bool launch_after = false;      // pasó por «arranque» desde que suelta
    int handbrake_closed_steps =
        0; // pasos con el freno de mano > kHandbrakeDecouple y el embrague sin abrir
    double weak_seconds = 0.0;      // «débil con gas» (analisis.py, launch_rows)
    double launch_seconds = 0.0;    // en «arranque» desde que suelta
    double min_rpm = 1e9;           // desde que suelta
    double below_idle_closed = 0.0; // s con el embrague cerrado y el motor bajo idle_rpm
    double gain_seconds = -1.0;     // desde que suelta hasta ganar 10 km/h
    double forward_seconds = -1.0;  // trompo: desde que suelta hasta 3 m/s hacia delante
    double peak_accel = 0.0;        // a adelante máxima desde que suelta (m/s², media de 0,1 s)
    double rpm_jump = 0.0;          // salto de rpm máximo en un paso desde que suelta
    // manejo-1 (revisión del plan, cambio 7): carga mínima de las cuatro ruedas desde que suelta
    // (0 si alguna se levanta) y veces que v adelante cruza −0,1 m/s (la condición del control).
    double min_load = 1e9;
    int crossings = 0;
    // Hasta 3 m/s hacia delante: tiempo con el control cortando, su corte medio (N·m) y el
    // deslizamiento medio hacia delante de las motrices con carga (ω·r − v_x) en esos pasos.
    double cut_seconds = 0.0;
    double mean_cut = 0.0;
    double mean_cut_slip = 0.0;
};

ClutchRun clutch_run(int gear, double spawn_kmh, ClutchEvent event, double brake_kmh,
                     TractionControl traction, Surface surface = Surface::Gravel) {
    const CarData& car = reference_car();
    SimWorld world;
    WorldDesc desc = drive_world(surface, spawn_kmh * kKmh, static_cast<std::int8_t>(gear),
                                 GearboxMode::Sequential);
    desc.aids.traction = traction;
    world.build(desc);
    world.seal();
    world.set_telemetry(true);
    ClutchRun r;
    int steps = 0;
    for (; steps < 10 * kStepsPerSecond; ++steps) {
        const DrivetrainOutput& d = world.car_controller().drivetrain();
        if (event == ClutchEvent::Handbrake1s && steps >= kStepsPerSecond) {
            break;
        }
        if (event == ClutchEvent::HandbrakeToLaunch &&
            (d.engine_omega < car.open_speed || steps >= 4 * kStepsPerSecond) && steps > 0) {
            break;
        }
        if (event == ClutchEvent::Brake && forward_speed(world) <= brake_kmh * kKmh) {
            break;
        }
        if (event == ClutchEvent::BrakeLock && steps >= kStepsPerSecond / 2) {
            break;
        }
        if (event == ClutchEvent::Spun && steps >= kStepsPerSecond / 4) {
            break;
        }
        const bool brake = event == ClutchEvent::Brake || event == ClutchEvent::BrakeLock;
        world.step(input(event == ClutchEvent::Spun ? 1.0 : 0.0, brake ? 1.0 : 0.0, 0.0,
                         brake ? std::uint16_t{0} : rally::sim::kButtonHandbrake));
        const rally::sim::CarTelemetry& tel = world.telemetry();
        if (!brake && tel.handbrake > rally::sim::kHandbrakeDecouple && !tel.clutch_open) {
            ++r.handbrake_closed_steps;
        }
    }
    r.event_seconds = static_cast<double>(steps) / kStepsPerSecond;
    const double v0 = forward_speed(world);
    r.release_kmh = v0 / kKmh;
    r.release_rpm = rpm(world);
    r.launch_at_release =
        world.car_controller().drivetrain().clutch == rally::sim::ClutchMode::Launch;
    constexpr int kWindow = kStepsPerSecond / 10;
    std::array<double, kWindow> recent{};
    double previous_rpm = r.release_rpm;
    bool was_against = v0 < -0.1;
    int cut_steps = 0;
    for (int step = 0; step < 8 * kStepsPerSecond; ++step) {
        world.step(input(1.0));
        const rally::sim::CarTelemetry& tel = world.telemetry();
        const DrivetrainOutput& d = world.car_controller().drivetrain();
        const double now_rpm = rpm(world);
        const double fwd = forward_speed(world);
        const bool launch = d.clutch == rally::sim::ClutchMode::Launch;
        r.launch_after = r.launch_after || launch;
        if (launch && d.gear != rally::sim::kNeutralGear) {
            r.launch_seconds += 1.0 / kStepsPerSecond;
            if (tel.throttle > 0.5f && !d.shifting &&
                d.clutch_torque < 0.25f * std::max(d.engine_torque, 1.0f)) {
                r.weak_seconds += 1.0 / kStepsPerSecond;
            }
        }
        r.min_rpm = std::min(r.min_rpm, now_rpm);
        if (!launch && d.engine_omega < car.idle_speed) {
            r.below_idle_closed += 1.0 / kStepsPerSecond;
        }
        r.rpm_jump = std::max(r.rpm_jump, std::abs(now_rpm - previous_rpm));
        for (int i = 0; i < kWheelCount; ++i) {
            const rally::sim::WheelOutput& w = world.car_controller().wheel(i);
            r.min_load = std::min(r.min_load, w.contact ? static_cast<double>(w.load) : 0.0);
        }
        const bool against_now = fwd < -0.1;
        if (against_now != was_against) {
            ++r.crossings;
        }
        was_against = against_now;
        if (r.forward_seconds < 0.0 && d.traction_torque_cut > 0.0f) {
            double slip = 0.0;
            int loaded = 0;
            for (int i = 0; i < kWheelCount; ++i) {
                const rally::sim::WheelOutput& w = world.car_controller().wheel(i);
                if (w.contact) {
                    slip += w.slip_x;
                    ++loaded;
                }
            }
            r.cut_seconds += 1.0 / kStepsPerSecond;
            r.mean_cut += d.traction_torque_cut;
            r.mean_cut_slip += loaded > 0 ? slip / loaded : 0.0;
            ++cut_steps;
        }
        previous_rpm = now_rpm;
        const std::size_t slot = static_cast<std::size_t>(step % kWindow);
        if (step >= kWindow) {
            r.peak_accel = std::max(r.peak_accel, (fwd - recent[slot]) * 10.0);
        }
        recent[slot] = fwd;
        if (r.gain_seconds < 0.0 && fwd >= v0 + 10.0 * kKmh) {
            r.gain_seconds = static_cast<double>(step + 1) / kStepsPerSecond;
        }
        if (r.forward_seconds < 0.0 && fwd >= 3.0) {
            r.forward_seconds = static_cast<double>(step + 1) / kStepsPerSecond;
        }
        if (r.gain_seconds >= 0.0 && (event != ClutchEvent::Spun || r.forward_seconds >= 0.0)) {
            break;
        }
    }
    if (cut_steps > 0) {
        r.mean_cut /= cut_steps;
        r.mean_cut_slip /= cut_steps;
    }
    check_lcp(world);
    return r;
}

// La referencia: la misma marcha a `kmh` con el embrague como lo deja la salida (cerrado si el
// lado de la caja va a open_rpm o más), gas a fondo hasta ganar 10 km/h.
double reference_gain(int gear, double kmh, TractionControl traction, bool& closed) {
    SimWorld world;
    WorldDesc desc = drive_world(Surface::Gravel, kmh * kKmh, static_cast<std::int8_t>(gear),
                                 GearboxMode::Sequential);
    desc.aids.traction = traction;
    world.build(desc);
    world.seal();
    const double v0 = forward_speed(world);
    for (int step = 0; step < 8 * kStepsPerSecond; ++step) {
        world.step(input(1.0));
        if (step == 0) {
            // La salida del tren motriz es la del último paso: el modo de la salida, tras el
            // primero.
            closed = world.car_controller().drivetrain().clutch == rally::sim::ClutchMode::Closed;
        }
        if (forward_speed(world) >= v0 + 10.0 * kKmh) {
            return static_cast<double>(step + 1) / kStepsPerSecond;
        }
    }
    return -1.0;
}

} // namespace

// manejo-medida (lote 10), premisa 2: tras el freno de mano (2ª a 30 km/h y 1ª a 32 km/h, el gas a
// 0) o una frenada fuerte (3ª de 50 a 15 km/h, sin ABS), gas a fondo. Solo informa: «débil con
// gas», rpm mínimas, tiempo bajo el ralentí con el embrague cerrado y el tiempo hasta ganar 10 km/h
// frente a la misma marcha a la velocidad de soltar con el embrague cerrado. También tras bloquear
// las ruedas y tras un trompo (hacia atrás con una marcha adelante). El prototipo del embrague se
// midió con este test en la copia de la tarea y no está en el código. Comprueba solo D3 (05, «Freno
// de mano y marcha atrás»): en 4×4 el freno de mano abre el embrague.
TEST_CASE("drivetrain: rolling clutch diagnosis, handbrake or hard braking and then throttle") {
    const rally::sim::JoltRuntime runtime;
    struct Case {
        const char* name;
        int gear;
        double kmh;
        ClutchEvent event;
        double brake_kmh;
    };
    constexpr std::array<Case, 10> kCases = {{
        {"2ª a 30 km/h, freno de mano 1 s", 2, 30.0, ClutchEvent::Handbrake1s, 0.0},
        {"2ª a 30 km/h, freno de mano hasta open_rpm", 2, 30.0, ClutchEvent::HandbrakeToLaunch,
         0.0},
        {"1ª a 32 km/h, freno de mano 1 s", 1, 32.0, ClutchEvent::Handbrake1s, 0.0},
        {"1ª a 32 km/h, freno de mano hasta open_rpm", 1, 32.0, ClutchEvent::HandbrakeToLaunch,
         0.0},
        {"3ª de 50 a 15 km/h, freno a fondo sin ABS", 3, 50.0, ClutchEvent::Brake, 15.0},
        // Los episodios largos de Lucas (embrague.csv) entran en «arranque» a 21–137 km/h con el
        // motor a ~1245 rpm: el lado de la caja tuvo que caer con las ruedas frenadas rodando
        // deprisa. Estos dos lo reproducen.
        {"2ª a 50 km/h, freno a fondo sin ABS 0,5 s", 2, 50.0, ClutchEvent::BrakeLock, 0.0},
        {"3ª a 70 km/h, freno a fondo sin ABS 0,5 s", 3, 70.0, ClutchEvent::BrakeLock, 0.0},
        // Pero los 8 episodios de más de 0,3 s de Lucas empiezan con el coche hacia atrás (de 9 a
        // 70 km/h) con una marcha adelante, tras un trompo: estos tres lo reproducen.
        {"trompo, 1ª a 30 km/h hacia atrás", 1, -30.0, ClutchEvent::Spun, 0.0},
        {"trompo, 1ª a 13 km/h hacia atrás", 1, -13.0, ClutchEvent::Spun, 0.0},
        {"trompo, 2ª a 40 km/h hacia atrás", 2, -40.0, ClutchEvent::Spun, 0.0},
    }};
    std::string table;
    for (const TractionControl traction : {TractionControl::Off, TractionControl::Low}) {
        for (const Case& c : kCases) {
            const ClutchRun r = clutch_run(c.gear, c.kmh, c.event, c.brake_kmh, traction);
            bool closed = false;
            const double reference = c.event == ClutchEvent::Spun
                                         ? -1.0
                                         : reference_gain(c.gear, r.release_kmh, traction, closed);
            char row[700];
            std::snprintf(
                row, sizeof(row),
                "control %s, %s: %.2f s de freno, suelta a %.1f km/h y %.0f rpm (embrague %s; pasa "
                "por "
                "«arranque» después: %s); débil con gas %.2f s, en «arranque» %.2f s; rpm "
                "mín. %.0f, bajo el ralentí con el embrague cerrado %.2f s; salto de rpm máx. "
                "en un paso %.0f; a máx. %.2f m/s²; +10 km/h en %.3f s, frente a %.3f s con la "
                "misma marcha a esa velocidad (embrague %s al salir); 3 m/s hacia delante en %.3f "
                "s\n",
                traction == TractionControl::Off ? "apagado" : "bajo", c.name, r.event_seconds,
                r.release_kmh, r.release_rpm, r.launch_at_release ? "en «arranque»" : "cerrado",
                r.launch_after ? "sí" : "no", r.weak_seconds, r.launch_seconds, r.min_rpm,
                r.below_idle_closed, r.rpm_jump, r.peak_accel, r.gain_seconds, reference,
                closed ? "cerrado" : "en «arranque»", r.forward_seconds);
            table += row;
            CHECK(r.handbrake_closed_steps == 0);
        }
    }
    MESSAGE("embrague rodando (grava, secuencial, gas a fondo al soltar):\n", table);
}

// manejo-1 (lote 10; mensajes/lote-10/manejo-1-respuesta.md §2, y revisión de la tarea, cambios 1
// y 3): trompos con una marcha adelante, el guion de `rolling clutch diagnosis` (hacia atrás con la
// marcha puesta, freno de mano y gas a fondo 0,25 s, y suelta con el gas), en asfalto y en grava.
// Desde que suelta: con el control bajo, 3 m/s hacia delante en 1,3 veces lo que tarda apagado
// como mucho (criterio 3); con el bajo y el alto, llega dentro de los 8 s del guion («ninguna
// trampa», criterio 1 en los trompos). Se informa, sin comprobarlo: la carga mínima (el criterio 5
// no cuenta en los trompos) y, con el control, cuánto corta y con qué deslizamiento hacia delante.
TEST_CASE("drivetrain: after a spin with a forward gear the traction control does not delay the "
          "way out") {
    const rally::sim::JoltRuntime runtime;
    struct Spin {
        int gear;
        double kmh;
    };
    constexpr std::array<Spin, 7> kSpins = {
        {{1, -13.0}, {1, -30.0}, {1, -40.0}, {2, -13.0}, {2, -30.0}, {2, -40.0}, {3, -70.0}}};
    std::string table;
    for (const Surface surface : {Surface::Asphalt, Surface::Gravel}) {
        for (const Spin& spin : kSpins) {
            char row[400];
            std::snprintf(row, sizeof(row), "%s, %dª a %.0f km/h hacia atrás:",
                          surface == Surface::Asphalt ? "asfalto" : "grava", spin.gear, -spin.kmh);
            std::string line = row;
            double off = -1.0;
            for (const TractionControl t :
                 {TractionControl::Off, TractionControl::Low, TractionControl::High}) {
                const ClutchRun r =
                    clutch_run(spin.gear, spin.kmh, ClutchEvent::Spun, 0.0, t, surface);
                if (t == TractionControl::Off) {
                    off = r.forward_seconds;
                }
                std::snprintf(
                    row, sizeof(row),
                    " %s: suelta a %.1f km/h, 3 m/s en %.3f s (%.2f × apagado), %d "
                    "cruces de −0,1 m/s, carga mín. %.0f N; corta %.2f s, %.0f N·m de "
                    "media, deslizamiento hacia delante %.2f m/s de media mientras corta;",
                    t == TractionControl::Off   ? "apagado"
                    : t == TractionControl::Low ? "bajo"
                                                : "alto",
                    r.release_kmh, r.forward_seconds, off > 0.0 ? r.forward_seconds / off : 0.0,
                    r.crossings, r.min_load, r.cut_seconds, r.mean_cut, r.mean_cut_slip);
                line += row;
                INFO(line);
                CHECK(r.release_kmh < 0.0);
                CHECK(r.forward_seconds > 0.0);
                if (t == TractionControl::Low) {
                    CHECK(r.forward_seconds <= 1.3 * off);
                }
            }
            table += line;
            table += '\n';
        }
    }
    MESSAGE("trompos con una marcha adelante (secuencial, gas a fondo al soltar):\n", table);
}

namespace {

// manejo-2 (lote 11), parte 4 (revisión de la tarea, cambios 2 y 9): salida con gas a fondo hasta
// 30 km/h en el sentido de la marcha, desde parado (1ª o R) o tras un trompo (el guion de
// clutch_run: hacia atrás con una marcha adelante, freno de mano y gas 0,25 s, y suelta). Losa
// centrada en el coche (800 × 800 m): los trompos de 3ª a 70 km/h no se salen de ella.
struct TractionStart {
    double seconds = -1.0;     // desde que suelta (o desde parado) hasta 30 km/h; −1: no llega
    double cut_fraction = 0.0; // de los pasos hasta 30 km/h con el control cortando (> 0 N·m)
    double mean_slip = 0.0;    // |ω·r − v_x| medio de las motrices con carga en la ventana de 2 s
    int window_steps = 0;      // pasos de la ventana medidos (kWindowSteps si se completa)
    int window_cut_steps = 0;  // pasos de la ventana con el control cortando
    double release_kmh = 0.0;
};

// La ventana del deslizamiento: 2 s desde el primer paso con d·v > 0,1 m/s. El bucle sigue hasta
// completarla aunque ya haya pasado de 30 km/h (revisión de Codex, vuelta 2: si no, cada nivel
// medía una ventana distinta); el tiempo es el del primer paso a 30 km/h.
constexpr int kWindowSteps = 2 * kStepsPerSecond;

TractionStart traction_start(const CarData& car, Surface surface, int gear, double kmh, bool spin,
                             TractionControl traction) {
    WorldDesc desc = drive_world(surface, kmh * kKmh, static_cast<std::int8_t>(gear),
                                 GearboxMode::Sequential, 600.0, car);
    desc.bodies[0].half_x = 400.0f;
    desc.bodies[0].half_z = 400.0f;
    desc.bodies[0].z = 0.0;
    desc.aids.traction = traction;
    SimWorld world;
    world.build(desc);
    world.seal();
    world.set_telemetry(true);
    if (spin) {
        run(world, input(1.0, 0.0, 0.0, rally::sim::kButtonHandbrake), kStepsPerSecond / 4);
    }
    TractionStart r;
    r.release_kmh = forward_speed(world) / kKmh;
    const double d = gear < 0 ? -1.0 : 1.0;
    int cut_steps = 0;
    int window_from = -1; // primer paso con d·v > 0,1 m/s
    double slip_sum = 0.0;
    int slip_n = 0;
    for (int steps = 0; steps < 12 * kStepsPerSecond; ++steps) {
        world.step(input(1.0));
        const DrivetrainOutput& out = world.car_controller().drivetrain();
        const bool cutting = out.traction_torque_cut > 0.0f;
        const double fwd = d * forward_speed(world);
        if (window_from < 0 && fwd > 0.1) {
            window_from = steps;
        }
        if (window_from >= 0 && steps < window_from + kWindowSteps) {
            ++r.window_steps;
            r.window_cut_steps += cutting ? 1 : 0;
            for (int i = 0; i < kWheelCount; ++i) {
                const rally::sim::WheelOutput& w = world.car_controller().wheel(i);
                if (w.contact &&
                    (i < 2 ? car.drive_front_share > 0.0f : car.drive_front_share < 1.0f)) {
                    slip_sum += std::abs(static_cast<double>(w.slip_x));
                    ++slip_n;
                }
            }
        }
        if (r.seconds < 0.0) {
            cut_steps += cutting ? 1 : 0;
            if (fwd >= 30.0 * kKmh) {
                r.seconds = static_cast<double>(steps + 1) / kStepsPerSecond;
                r.cut_fraction = static_cast<double>(cut_steps) / static_cast<double>(steps + 1);
            } else if (steps + 1 >= 10 * kStepsPerSecond) {
                r.cut_fraction = static_cast<double>(cut_steps) / static_cast<double>(steps + 1);
                break; // no llega a 30 km/h en 10 s
            }
        }
        if (r.seconds > 0.0 && r.window_steps >= kWindowSteps) {
            break;
        }
    }
    r.mean_slip = slip_n > 0 ? slip_sum / slip_n : 0.0;
    check_lcp(world);
    return r;
}

} // namespace

// manejo-2 (lote 11), parte 4 (prompt y revisión de la tarea, cambio 9): con mid_awd_turbo.car (el
// coche de Lucas), por familia (1ª desde parado, R desde parado, los 14 trompos de arriba) y en el
// peor caso de cada una, el tiempo hasta 30 km/h frente al del control apagado: 1. «bajo» en grava
// ≤ 1,05 veces; 2. «alto» en grava y en asfalto ≤ 1,15 veces; 3. el deslizamiento medio de las
// motrices en los 2 s desde que el coche va en el sentido de la marcha, menor que apagado en los
// dos niveles, en las salidas desde parado y en los trompos. Se informan la fracción del tiempo
// cortando, la bajada del deslizamiento, nieve, arena y tierra, y reference.car. La ventana de 3
// se completa siempre (480 pasos) en los tres niveles. Un caso sale de 3 solo si el control no
// corta en ningún paso de la ventana con ninguno de los dos niveles: entonces no hay nada que
// limitar y el deslizamiento es el de «no» por construcción (en asfalto, 3ª desde −70 km/h).
// 1 y 2 solo se informan: con el control de hoy no se cumplen (P5 de la revisión se cumple: marcha
// atrás en grava 1,23 ×, trompos en asfalto 1,23 ×) y ninguna de sus constantes globales lo
// arregla dentro de los tests de test_aids.cpp que deben seguir pasando (límites 2,2 / 1,4: marcha
// atrás 1,22 ×). La pérdida es del reparto: el control corta el motor entero por la rueda que más
// desliza; hacia atrás la carga pasa al eje delantero, la trasera (67 % del par) llega a su
// permitido y la delantera se queda en 0,25 m/s de deslizamiento (mensajes/manejo-2-informe.md).
// La parte 4 se queda como estaba (revisión de la tarea, cambio 9); se comprueba 3, y 4 es
// test_drivetrain.cpp «traction control engaging against the motion».
TEST_CASE("drivetrain: traction control low and high do not slow the way out to 30 km/h on the "
          "manejo-2 car") {
    const rally::sim::JoltRuntime runtime;
    struct Case {
        const char* family;
        int gear;
        double kmh;
        bool spin;
    };
    constexpr std::array<Case, 9> kCases = {{{"parado", 1, 0.0, false},
                                             {"parado", -1, 0.0, false},
                                             {"trompo", 1, -13.0, true},
                                             {"trompo", 1, -30.0, true},
                                             {"trompo", 1, -40.0, true},
                                             {"trompo", 2, -13.0, true},
                                             {"trompo", 2, -30.0, true},
                                             {"trompo", 2, -40.0, true},
                                             {"trompo", 3, -70.0, true}}};
    std::string table;
    char row[400];
    for (const bool lucas : {true, false}) {
        const CarData& car = lucas ? data_car("mid_awd_turbo") : reference_car();
        for (const Surface surface :
             {Surface::Gravel, Surface::Asphalt, Surface::Dirt, Surface::Snow, Surface::Sand}) {
            const bool main_surface = surface == Surface::Gravel || surface == Surface::Asphalt;
            const char* surface_name = surface == Surface::Gravel    ? "grava"
                                       : surface == Surface::Asphalt ? "asfalto"
                                       : surface == Surface::Dirt    ? "tierra"
                                       : surface == Surface::Snow    ? "nieve"
                                                                     : "arena";
            std::array<double, 3> worst_low{}; // por familia: 1ª, R, trompo
            std::array<double, 3> worst_high{};
            for (const Case& c : kCases) {
                if (!main_surface && (c.spin || c.gear < 0)) {
                    continue;
                }
                std::array<TractionStart, 3> r{};
                for (const TractionControl t :
                     {TractionControl::Off, TractionControl::Low, TractionControl::High}) {
                    r[static_cast<std::size_t>(t)] =
                        traction_start(car, surface, c.gear, c.kmh, c.spin, t);
                }
                // Un nivel que no llega a 30 km/h cuenta como fallo de 1 y 2 (revisión del plan,
                // cambio 5).
                const double off = r[0].seconds;
                const double low = r[1].seconds > 0.0 ? r[1].seconds / off : 1e9;
                const double high = r[2].seconds > 0.0 ? r[2].seconds / off : 1e9;
                const std::size_t family = c.spin ? 2 : c.gear < 0 ? 1 : 0;
                worst_low[family] = std::max(worst_low[family], low);
                worst_high[family] = std::max(worst_high[family], high);
                std::snprintf(row, sizeof(row),
                              "  %s, %s, %s%d a %.0f km/h: hasta 30 km/h no %.3f s · bajo %.3f s "
                              "(%.3f ×, corta el %.0f %%) · alto %.3f s (%.3f ×, %.0f %%); "
                              "deslizamiento 2 s no %.2f · bajo %.2f (%+.0f %%) · alto %.2f "
                              "(%+.0f %%) m/s\n",
                              lucas ? "mid_awd_turbo" : "reference", surface_name,
                              c.gear < 0 ? "R" : "", c.gear < 0 ? 0 : c.gear, -c.kmh, off,
                              r[1].seconds, low, 100.0 * r[1].cut_fraction, r[2].seconds, high,
                              100.0 * r[2].cut_fraction, r[0].mean_slip, r[1].mean_slip,
                              100.0 * (r[1].mean_slip / r[0].mean_slip - 1.0), r[2].mean_slip,
                              100.0 * (r[2].mean_slip / r[0].mean_slip - 1.0));
                const bool idle = r[1].window_cut_steps == 0 && r[2].window_cut_steps == 0;
                std::string line = row;
                if (idle) {
                    line.insert(line.size() - 1,
                                " (el control no corta en la ventana: fuera de 3)");
                }
                table += line;
                INFO(line);
                CHECK(off > 0.0);
                CHECK(r[1].seconds > 0.0);
                CHECK(r[2].seconds > 0.0);
                for (const TractionStart& t : r) {
                    CHECK(t.window_steps == kWindowSteps);
                }
                // 4.3 solo se exige donde el control corta en algún nivel: si no corta en ningún
                // paso de la ventana ni en «bajo» ni en «alto», no hay nada que limitar y el
                // deslizamiento es el de «no» por construcción. En mid_awd_turbo solo afecta al
                // trompo en asfalto en 3ª desde −70 km/h (0,39 m/s en los tres niveles). Aprobado
                // por el consultor el 2026-12-17; no relaja ningún umbral.
                if (lucas && main_surface && !idle) {
                    CHECK(r[1].mean_slip < r[0].mean_slip); // 3
                    CHECK(r[2].mean_slip < r[0].mean_slip);
                }
            }
            if (!main_surface) {
                continue;
            }
            std::snprintf(row, sizeof(row),
                          "%s, %s, peor caso (1ª / R / trompo): bajo %.3f / %.3f / %.3f ×, alto "
                          "%.3f / %.3f / %.3f ×\n",
                          lucas ? "mid_awd_turbo" : "reference", surface_name, worst_low[0],
                          worst_low[1], worst_low[2], worst_high[0], worst_high[1], worst_high[2]);
            table += row;
        }
    }
    MESSAGE("manejo-2, parte 4: salidas hasta 30 km/h (secuencial, gas a fondo):\n", table);
}

TEST_CASE("drivetrain: moving, sequential first goes to N and back only below the limiter; "
          "automatic ignores down") {
    const rally::sim::JoltRuntime runtime;
    const CarData& car = reference_car();
    {
        // Secuencial, en 1ª a 40 km/h: bajar da N; subir vuelve a 1ª (5000 rpm).
        SimWorld world;
        world.build(drive_world(Surface::Asphalt, 40.0 * kKmh, 1, GearboxMode::Sequential));
        world.seal();
        press(world, rally::sim::kButtonShiftDown);
        CHECK(world.car_controller().gear() == rally::sim::kNeutralGear);
        press(world, rally::sim::kButtonShiftUp);
        CHECK(world.car_controller().gear() == 1);
        check_lcp(world);
    }
    {
        // Secuencial, en N a 80 km/h: 1ª daría ~10 000 rpm; se rechaza.
        SimWorld world;
        world.build(drive_world(Surface::Asphalt, 80.0 * kKmh, rally::sim::kNeutralGear,
                                GearboxMode::Sequential));
        world.seal();
        press(world, rally::sim::kButtonShiftUp);
        CHECK(world.car_controller().gear() == rally::sim::kNeutralGear);
        check_lcp(world);
    }
    {
        // Automático, en marcha (3ª a 60 km/h, ~4900 rpm: sin cambio propio): bajar no hace nada.
        SimWorld world;
        world.build(drive_world(Surface::Asphalt, 60.0 * kKmh, 3));
        world.seal();
        const int gear = world.car_controller().gear();
        press(world, rally::sim::kButtonShiftDown, input(0.2));
        CHECK(world.car_controller().gear() == gear);
        CHECK_FALSE(world.car_controller().drivetrain().shifting);
        check_lcp(world);
    }
    (void)car;
}

TEST_CASE("drivetrain: after building or resetting the car is in first at idle with no boost") {
    const rally::sim::JoltRuntime runtime;
    SimWorld world;
    world.build(rally::sim::zone_world(Surface::Gravel, reference_car()));
    world.seal();
    CHECK(world.car_controller().gear() == 1);
    run(world, input(1.0), 6 * kStepsPerSecond);
    REQUIRE(world.car_controller().gear() > 1);
    REQUIRE(world.car_controller().drivetrain().boost > 0.0f);
    world.step(input(0.0, 0.0, 0.0, rally::sim::kButtonReset));
    const DrivetrainOutput& d = world.car_controller().drivetrain();
    CHECK(world.car_controller().gear() == 1);
    CHECK(d.engine_omega == doctest::Approx(reference_car().idle_speed).epsilon(0.02));
    CHECK(d.boost == 0.0f);
    CHECK_FALSE(d.shifting);
    check_lcp(world);
}

// --- 8. Central y autoblocante ---------------------------------------------------------------

TEST_CASE("drivetrain: with the front on asphalt and the rear on snow the front gets more than "
          "33 percent") {
    const rally::sim::JoltRuntime runtime;
    const CarData& car = reference_car();
    // Asfalto delante (z < −0,4) y nieve detrás, en losas que se solapan 0,5 m (de −0,65 a
    // −0,15): las delanteras (z = −1,27) quedan a 0,6 m del solape; las traseras (z = +1,27)
    // llegan a él tras ~1,4 m.
    WorldDesc desc;
    desc.car = true;
    desc.car_data = car;
    rally::sim::BoxDesc asphalt = rally::tests::slab(Surface::Asphalt, false, 600.0);
    asphalt.z = -0.15 - 300.0;
    rally::sim::BoxDesc snow = rally::tests::slab(Surface::Snow, false, 40.0);
    snow.z = -0.65 + 20.0;
    desc.bodies = {asphalt, snow};
    SimWorld world;
    world.build(desc);
    world.seal();
    run(world, SimInput{}, kStepsPerSecond / 2);
    REQUIRE(world.car_controller().wheel(0).surface == Surface::Asphalt);
    REQUIRE(world.car_controller().wheel(2).surface == Surface::Snow);
    const double start_z = world.car_pose().z;
    double front_sum = 0.0;
    double total_sum = 0.0;
    double max_dw = 0.0;
    int measured = 0;
    while (world.car_pose().z > start_z - 1.3 && measured < 4 * kStepsPerSecond) {
        world.step(input(1.0));
        const DrivetrainOutput& d = world.car_controller().drivetrain();
        REQUIRE(world.car_controller().wheel(2).surface == Surface::Snow);
        max_dw = std::max(max_dw, std::abs(static_cast<double>(d.center_slip)));
        // Desde que el embrague pasa par de verdad (el primer cuarto de segundo, no).
        if (measured >= kStepsPerSecond / 4) {
            front_sum += d.axle_torque[0];
            total_sum += d.axle_torque[0] + d.axle_torque[1];
        }
        ++measured;
    }
    const double share = front_sum / total_sum;
    MESSAGE("delanteras en asfalto y traseras en nieve, a fondo desde parado (",
            static_cast<double>(measured) / kStepsPerSecond,
            " s hasta el solape): par al eje "
            "delantero ",
            share * 100.0, " % (reparto 33 %), |Δω| del central máx. ", max_dw, " rad/s");
    CHECK(share > 0.33 * 1.2); // ≥ 20 % más que el reparto (valor de partida del viscoacoplador)
    CHECK(max_dw < 50.0);
    check_lcp(world);
}

TEST_CASE("drivetrain: with a front wheel in the air the other one gets at least the preload") {
    const rally::sim::JoltRuntime runtime;
    const CarData& car = reference_car();
    // Suelo de asfalto con un hueco de 1 × 1 m bajo la delantera izquierda (x = −0,715,
    // z = −1,27): tres losas alrededor.
    WorldDesc desc;
    desc.car = true;
    desc.car_data = car;
    const auto box = [](double x0, double x1, double z0, double z1) {
        rally::sim::BoxDesc b;
        b.x = 0.5 * (x0 + x1);
        b.z = 0.5 * (z0 + z1);
        b.y = -0.5;
        b.half_x = static_cast<float>(0.5 * (x1 - x0));
        b.half_y = 0.5f;
        b.half_z = static_cast<float>(0.5 * (z1 - z0));
        b.surface = Surface::Asphalt;
        return b;
    };
    desc.bodies = {box(-20.0, 20.0, -0.77, 20.0), box(-20.0, -1.215, -40.0, -0.77),
                   box(-0.215, 20.0, -40.0, -0.77), box(-1.215, -0.215, -40.0, -1.77)};
    SimWorld world;
    world.build(desc);
    world.seal();
    run(world, SimInput{}, kStepsPerSecond);
    REQUIRE_FALSE(world.car_controller().wheel(rally::sim::kFrontLeft).contact);
    REQUIRE(world.car_controller().wheel(rally::sim::kFrontRight).contact);
    // Desde que el eje lleva más del doble de la precarga, la derecha recibe al menos la
    // precarga, pegada (las dos giran igual) o deslizando (la izquierda gira más deprisa).
    double min_fr_torque = 1e9;
    double min_lock_slipping = 1e9;
    int measured = 0;
    int slipping = 0;
    for (int s = 0; s < kStepsPerSecond; ++s) {
        world.step(input(1.0));
        const rally::sim::CarController& c = world.car_controller();
        if (c.wheel(rally::sim::kFrontLeft).contact) {
            break;
        }
        const DrivetrainOutput& d = c.drivetrain();
        if (d.axle_torque[0] < 2.0f * car.lsd_front_preload) {
            continue;
        }
        ++measured;
        min_fr_torque =
            std::min(min_fr_torque,
                     static_cast<double>(c.wheel(rally::sim::kFrontRight).fx) * car.wheel_radius);
        if (c.wheel(rally::sim::kFrontLeft).omega > c.wheel(rally::sim::kFrontRight).omega + 0.5f) {
            ++slipping;
            min_lock_slipping = std::min(min_lock_slipping, static_cast<double>(d.lsd_torque[0]));
        }
    }
    MESSAGE("delantera izquierda en el aire: ", measured,
            " pasos con el eje por encima del doble "
            "de la precarga (",
            slipping, " con el autoblocante deslizando, par de bloqueo mínimo ", min_lock_slipping,
            " N·m); par de la derecha al suelo mínimo ", min_fr_torque, " N·m (precarga ",
            car.lsd_front_preload, ")");
    REQUIRE(measured > 0);
    CHECK(min_fr_torque >= car.lsd_front_preload);
    if (slipping > 0) {
        CHECK(min_lock_slipping >= car.lsd_front_preload * 0.999);
    }
    check_lcp(world);
}

// --- 9. Freno de mano en 4×4 -----------------------------------------------------------------

TEST_CASE("drivetrain: the handbrake at 60 km/h on gravel locks the rear, the front rolls, and "
          "release does not ring") {
    const rally::sim::JoltRuntime runtime;
    const CarData& car = reference_car();
    SimWorld world;
    world.build(drive_world(Surface::Gravel, 60.0 * kKmh));
    world.seal();
    run(world, input(0.2), kStepsPerSecond / 4);
    int locked_at = -1;
    double min_front_ratio = 1e9;
    const SimInput pull = input(0.0, 0.0, 0.0, rally::sim::kButtonHandbrake);
    for (int s = 0; s < kStepsPerSecond / 2; ++s) {
        world.step(pull);
        const rally::sim::CarController& c = world.car_controller();
        const double v = speed(world);
        const double rolling = v / car.wheel_radius;
        const bool rear_locked = c.wheel(rally::sim::kRearLeft).omega < 0.05 * rolling &&
                                 c.wheel(rally::sim::kRearRight).omega < 0.05 * rolling;
        if (rear_locked && locked_at < 0) {
            locked_at = s + 1;
        }
        min_front_ratio =
            std::min({min_front_ratio, c.wheel(0).omega / rolling, c.wheel(1).omega / rolling});
    }
    // Al soltar: Δω del central sin oscilar (como mucho 2 cambios de signo en 0,5 s).
    int changes = 0;
    int last = 0;
    for (int s = 0; s < kStepsPerSecond / 2; ++s) {
        world.step(input(0.2));
        const float dw = world.car_controller().drivetrain().center_slip;
        const int sign = dw > 1e-3f ? 1 : (dw < -1e-3f ? -1 : 0);
        if (sign != 0) {
            if (last != 0 && sign != last) {
                ++changes;
            }
            last = sign;
        }
    }
    MESSAGE("freno de mano en grava a 60 km/h: traseras bloqueadas en ",
            static_cast<double>(locked_at) / kStepsPerSecond, " s; delanteras, ω/(v/r) mínimo ",
            min_front_ratio, "; al soltar, ", changes, " cambios de signo de Δω en 0,5 s");
    REQUIRE(locked_at > 0);
    CHECK(locked_at <= kStepsPerSecond / 5);
    CHECK(min_front_ratio > 0.8);
    CHECK(changes <= 2);
    check_lcp(world);
}

// --- 10. Estabilidad -------------------------------------------------------------------------

namespace {

struct Hold {
    int rpm_changes = 0;    // cambios de signo de ΔRPM entre pasos (|Δ| ≥ 0,5 rpm)
    double rpm_resid = 0.0; // desviación típica respecto a la media móvil de 5 pasos, rpm
    int slip_changes = 0;   // cambios de signo de ω·r − v, máximo de las ruedas
};

// Mide el último medio segundo de un tramo de `steps` pasos con la entrada `in`.
Hold hold_segment(SimWorld& world, const SimInput& in, int steps) {
    const int window = kStepsPerSecond / 2;
    std::vector<double> rpms;
    std::array<int, kWheelCount> last{};
    std::array<int, kWheelCount> changes{};
    for (int s = 0; s < steps; ++s) {
        world.step(in);
        if (s < steps - window) {
            continue;
        }
        rpms.push_back(rpm(world));
        for (int i = 0; i < kWheelCount; ++i) {
            const auto k = static_cast<std::size_t>(i);
            const rally::sim::WheelOutput& w = world.car_controller().wheel(i);
            if (w.locked) {
                last[k] = 0;
                continue;
            }
            const int sign = w.slip_x > 0.0f ? 1 : (w.slip_x < 0.0f ? -1 : 0);
            if (sign != 0) {
                if (last[k] != 0 && sign != last[k]) {
                    ++changes[k];
                }
                last[k] = sign;
            }
        }
    }
    Hold out;
    int last_sign = 0;
    for (std::size_t i = 1; i < rpms.size(); ++i) {
        const double d = rpms[i] - rpms[i - 1];
        const int sign = d >= 0.5 ? 1 : (d <= -0.5 ? -1 : 0);
        if (sign != 0) {
            if (last_sign != 0 && sign != last_sign) {
                ++out.rpm_changes;
            }
            last_sign = sign;
        }
    }
    // Residuo respecto a la media móvil centrada de 5 pasos (~21 ms): recoge el temblor de paso
    // a paso y no la tendencia (la subida al limitador o la de la presión, que dobla la curva
    // dentro de la ventana).
    double sq = 0.0;
    int count = 0;
    for (std::size_t i = 2; i + 2 < rpms.size(); ++i) {
        const double mean = (rpms[i - 2] + rpms[i - 1] + rpms[i] + rpms[i + 1] + rpms[i + 2]) / 5.0;
        const double r = rpms[i] - mean;
        sq += r * r;
        ++count;
    }
    const double n = static_cast<double>(count);
    out.rpm_resid = std::sqrt(sq / n);
    out.slip_changes = *std::max_element(changes.begin(), changes.end());
    return out;
}

} // namespace

TEST_CASE("drivetrain: in every gear at three speeds and in neutral the rpm do not oscillate") {
    const rally::sim::JoltRuntime runtime;
    const CarData& car = reference_car();
    std::string table = "marcha | rpm de salida | acelerador 0 → 1 → 0: cambios ΔRPM, σ (rpm), "
                        "cambios ω·r − v\n";
    int worst_changes = 0;
    double worst_resid = 0.0;
    int worst_slip = 0;
    for (int gear = 0; gear <= rally::sim::kGearCount; ++gear) {
        for (const double start : {2500.0, 5000.0, 7500.0}) {
            // En N, las mismas velocidades que en 3ª.
            const double ratio = rally::sim::gear_ratio(car, gear == 0 ? 3 : gear);
            const double v = start * kRpm / ratio * car.wheel_radius;
            SimWorld world;
            world.build(drive_world(Surface::Asphalt, v, static_cast<std::int8_t>(gear),
                                    GearboxMode::Sequential, 4000.0));
            world.seal();
            std::string row = std::to_string(gear) + " | " + std::to_string(int(start)) + " |";
            for (const double throttle : {0.0, 1.0, 0.0}) {
                const Hold h = hold_segment(world, input(throttle), kStepsPerSecond);
                char cell[80];
                std::snprintf(cell, sizeof(cell), " %d, %.2f, %d;", h.rpm_changes, h.rpm_resid,
                              h.slip_changes);
                row += cell;
                worst_changes = std::max(worst_changes, h.rpm_changes);
                worst_resid = std::max(worst_resid, h.rpm_resid);
                worst_slip = std::max(worst_slip, h.slip_changes);
            }
            table += row + "\n";
            check_lcp(world);
        }
    }
    MESSAGE("estabilidad del tren motriz (último 0,5 s de cada tramo de 1 s):\n", table,
            "peor: ", worst_changes, " cambios de ΔRPM, σ ", worst_resid, " rpm, ", worst_slip,
            " cambios de ω·r − v");
    CHECK(worst_changes <= 2);
    CHECK(worst_resid <= 10.0);
    CHECK(worst_slip <= 2);
}

// --- 11. Configuraciones ---------------------------------------------------------------------

TEST_CASE("drivetrain: the four configurations load and their 0 to 100 and drive layout") {
    const rally::sim::JoltRuntime runtime;
    std::string table = "configuración | masa | reparto de peso | potencia máx. | tracción | "
                        "0-100 asfalto\n";
    for (const char* name :
         {"mid_awd_turbo", "front_awd_turbo_5cyl", "front_rwd_na", "front_awd_turbo_groupa"}) {
        const CarData& car = data_car(name);
        double best = 0.0;
        for (double r = 1000.0; r <= car.limiter_speed / kRpm; r += 10.0) {
            const auto omega = static_cast<float>(r * kRpm);
            best = std::max(best, static_cast<double>(
                                      rally::sim::engine_torque(car, omega, 1.0f, car.boost_max)) *
                                      omega);
        }
        const Launch l = launch(Surface::Asphalt, car);
        char row[200];
        std::snprintf(row, sizeof(row),
                      "%s | %.0f kg | %.0f/%.0f | %.0f kW (%.0f CV) | %s | %.2f s\n", name,
                      car.mass, car.front_weight * 100.0, 100.0 - car.front_weight * 100.0,
                      best / 1000.0, best / 735.5,
                      car.drive_front_share == 0.0f
                          ? "propulsión"
                          : ("4x4 " + std::to_string(int(car.drive_front_share * 100.0 + 0.5)) +
                             "/" + std::to_string(int(100.5 - car.drive_front_share * 100.0)))
                                .c_str(),
                      l.to_100);
        table += row;
        CHECK(l.to_100 > 0.0);
        CHECK(l.min_rpm >= 950.0);
    }
    MESSAGE("las cuatro configuraciones:\n", table);
}

TEST_CASE("drivetrain: front_rwd_na sends nothing to the front axle") {
    const rally::sim::JoltRuntime runtime;
    SimWorld world;
    world.build(drive_world(Surface::Gravel, 0.0, rally::sim::kSpawnGearBySpeed,
                            GearboxMode::Automatic, 600.0, data_car("front_rwd_na")));
    world.seal();
    double front = 0.0;
    double rear = 0.0;
    for (int s = 0; s < 3 * kStepsPerSecond; ++s) {
        world.step(input(1.0, 0.0, s > kStepsPerSecond ? 0.5 : 0.0));
        const DrivetrainOutput& d = world.car_controller().drivetrain();
        front = std::max(front, std::abs(static_cast<double>(d.axle_torque[0])));
        rear = std::max(rear, std::abs(static_cast<double>(d.axle_torque[1])));
    }
    MESSAGE("front_rwd_na: par máximo delantero ", front, " N·m, trasero ", rear, " N·m");
    CHECK(front == 0.0);
    CHECK(rear > 500.0);
    check_lcp(world);
}

TEST_CASE("drivetrain: mid_awd_turbo without slip sends 67 percent to the rear") {
    const rally::sim::JoltRuntime runtime;
    SimWorld world;
    world.build(drive_world(Surface::Asphalt, 70.0 * kKmh, rally::sim::kSpawnGearBySpeed,
                            GearboxMode::Automatic, 2000.0, data_car("mid_awd_turbo")));
    world.seal();
    run(world, input(0.25), kStepsPerSecond);
    double front = 0.0;
    double total = 0.0;
    double max_dw = 0.0;
    for (int s = 0; s < kStepsPerSecond; ++s) {
        world.step(input(0.25));
        const DrivetrainOutput& d = world.car_controller().drivetrain();
        front += d.axle_torque[0];
        total += d.axle_torque[0] + d.axle_torque[1];
        max_dw = std::max(max_dw, std::abs(static_cast<double>(d.center_slip)));
    }
    const double rear_share = 1.0 - front / total;
    MESSAGE("mid_awd_turbo a 70 km/h con 25 % de acelerador: trasero / total ", rear_share,
            ", |Δω| máx. ", max_dw, " rad/s");
    CHECK(rear_share == doctest::Approx(0.67).epsilon(0.02 / 0.67));
    check_lcp(world);
}

TEST_CASE("drivetrain: a rear-drive car with a viscous coupling or a front diff fails to load") {
    std::string text = rally::tests::reference_car_text();
    const auto set = [&](const std::string& from, const std::string& to) {
        std::string t = text;
        const std::size_t at = t.find(from);
        REQUIRE(at != std::string::npos);
        t.replace(at, from.size(), to);
        return t;
    };
    const rally::sim::CarParseResult rwd_viscous = rally::sim::parse_car(
        set("front_share = 0.33        # reparto 33/67", "front_share = 0 # reparto"),
        rally::sim::CarKeys::Sim);
    CHECK_FALSE(rwd_viscous.ok);
    MESSAGE("propulsión con viscoacoplador: ", rwd_viscous.error);
    // Histéresis del automático imposible: bajar por encima de subir.
    const rally::sim::CarParseResult hunt = rally::sim::parse_car(
        set("downshift_rpm_full = 4200", "downshift_rpm_full = 7000"), rally::sim::CarKeys::Sim);
    CHECK_FALSE(hunt.ok);
    MESSAGE("histéresis: ", hunt.error);
    // Curva de par con rpm que no crecen.
    const rally::sim::CarParseResult curve =
        rally::sim::parse_car(set("3000 = 175.5", "1500 = 175.5"), rally::sim::CarKeys::Sim);
    CHECK_FALSE(curve.ok);
    MESSAGE("curva: ", curve.error);
    CHECK(curve.error.rfind("línea ", 0) == 0);
}

// --- Regímenes del plan ----------------------------------------------------------------------

TEST_CASE("drivetrain: at rest in first with no input the engine idles and the car stays put") {
    const rally::sim::JoltRuntime runtime;
    SimWorld world;
    world.build(drive_world(Surface::Asphalt));
    world.seal();
    run(world, SimInput{}, kStepsPerSecond);
    const rally::sim::BodyPose start = world.car_pose();
    double lo = 1e9;
    double hi = 0.0;
    for (int s = 0; s < 10 * kStepsPerSecond; ++s) {
        world.step(SimInput{});
        lo = std::min(lo, rpm(world));
        hi = std::max(hi, rpm(world));
    }
    const rally::sim::BodyPose end = world.car_pose();
    const double moved = std::hypot(end.x - start.x, end.z - start.z);
    MESSAGE("parado en 1ª 10 s: rpm entre ", lo, " y ", hi, "; desplazamiento ", moved * 1000.0,
            " mm");
    CHECK(lo >= 980.0);
    CHECK(hi <= 1020.0);
    CHECK(moved < 0.001);
    CHECK(world.car_controller().gear() == 1);
    check_lcp(world);
}

TEST_CASE("drivetrain: a 20 percent throttle start never stalls on flat ground or the 15 percent "
          "ramp") {
    const rally::sim::JoltRuntime runtime;
    std::string table;
    for (const Surface surface : kAllSurfaces) {
        for (const bool ramp : {false, true}) {
            WorldDesc desc = ramp ? rally::tests::ramp_world(rally::tests::kRampGrade, surface)
                                  : drive_world(surface);
            if (ramp) {
                desc.car_spawn.y = 0.25;
            }
            SimWorld world;
            world.build(desc);
            world.seal();
            run(world, input(0.0, 1.0), 3 * kStepsPerSecond);
            const rally::sim::BodyPose start = world.car_pose();
            double lo = 1e9;
            for (int s = 0; s < 4 * kStepsPerSecond; ++s) {
                world.step(input(0.2));
                lo = std::min(lo, rpm(world));
            }
            const rally::sim::BodyPose end = world.car_pose();
            const double moved = std::hypot(end.x - start.x, end.z - start.z);
            char row[120];
            std::snprintf(row, sizeof(row), "%s %s: rpm mínimas %.0f, %.1f m en 4 s\n",
                          rally::sim::surface_name(surface), ramp ? "rampa" : "llano", lo, moved);
            table += row;
            CHECK(lo >= 950.0);
            check_lcp(world);
        }
    }
    MESSAGE("arranque con el 20 % de acelerador:\n", table);
}

TEST_CASE("drivetrain: full braking from 100 km/h in third never takes the rpm below idle") {
    const rally::sim::JoltRuntime runtime;
    for (const Surface surface : {Surface::Asphalt, Surface::Gravel}) {
        SimWorld world;
        world.build(drive_world(surface, 100.0 * kKmh, 3));
        world.seal();
        double lo = 1e9;
        for (int s = 0; s < 8 * kStepsPerSecond; ++s) {
            world.step(input(0.0, 1.0));
            lo = std::min(lo, rpm(world));
        }
        MESSAGE(rally::sim::surface_name(surface),
                ": frenada a fondo desde 100 km/h en 3ª: rpm "
                "mínimas ",
                lo, "; al final ", speed(world), " m/s en ", world.car_controller().gear(), "ª");
        CHECK(lo >= 950.0);
        CHECK(speed(world) < 0.01);
        check_lcp(world);
    }
}

TEST_CASE("drivetrain: lifting off in third at 100 km/h brakes with the engine without locking "
          "the rear") {
    const rally::sim::JoltRuntime runtime;
    const CarData& car = reference_car();
    const auto decel = [&](bool neutral) {
        SimWorld world;
        world.build(drive_world(Surface::Asphalt, 100.0 * kKmh,
                                neutral ? rally::sim::kNeutralGear : std::int8_t{3},
                                GearboxMode::Sequential));
        world.seal();
        const double v0 = speed(world);
        double worst_kappa = 0.0;
        for (int s = 0; s < kStepsPerSecond; ++s) {
            world.step(SimInput{});
            for (const int i : {rally::sim::kRearLeft, rally::sim::kRearRight}) {
                worst_kappa = std::min(worst_kappa,
                                       static_cast<double>(world.car_controller().wheel(i).kappa));
            }
        }
        check_lcp(world);
        return std::pair{v0 - speed(world), worst_kappa};
    };
    const auto [engine, kappa] = decel(false);
    const auto [coast, coast_kappa] = decel(true);
    MESSAGE("1 s sin acelerador desde 100 km/h: en 3ª ", engine, " m/s menos (κ_r trasero mínimo ",
            kappa, "); en N ", coast, " m/s menos");
    CHECK(engine > coast * 1.2);
    CHECK(kappa > -car.tire(Surface::Asphalt).slip_ratio_peak);
    (void)coast_kappa;
}

TEST_CASE("drivetrain: a sequential downshift from fourth to third at 100 km/h blips and keeps "
          "the rear rolling") {
    const rally::sim::JoltRuntime runtime;
    const CarData& car = reference_car();
    SimWorld world;
    world.build(drive_world(Surface::Asphalt, 100.0 * kKmh, 4, GearboxMode::Sequential));
    world.seal();
    run(world, input(0.0), kStepsPerSecond / 4);
    const double before = rpm(world);
    world.step(input(0.0, 0.0, 0.0, rally::sim::kButtonShiftDown));
    double worst_kappa = 0.0;
    double peak_rpm = 0.0;
    for (int s = 0; s < kStepsPerSecond / 2; ++s) {
        world.step(SimInput{});
        peak_rpm = std::max(peak_rpm, rpm(world));
        for (const int i : {rally::sim::kRearLeft, rally::sim::kRearRight}) {
            worst_kappa =
                std::min(worst_kappa, static_cast<double>(world.car_controller().wheel(i).kappa));
        }
    }
    MESSAGE("reducción de 4ª a 3ª a 100 km/h: de ", before, " rpm, golpe de gas hasta ", peak_rpm,
            " rpm; κ_r trasero mínimo ", worst_kappa, " (pico ",
            -car.tire(Surface::Asphalt).slip_ratio_peak, ")");
    CHECK(world.car_controller().gear() == 3);
    CHECK(peak_rpm > before + 1000.0);
    CHECK(worst_kappa > -car.tire(Surface::Asphalt).slip_ratio_peak);
    check_lcp(world);
}

TEST_CASE("drivetrain: with all four wheels in the air flat out the engine stays at the limiter") {
    const rally::sim::JoltRuntime runtime;
    // Secuencial (el automático subiría a 7800 rpm) y ~1,3 s de caída: el motor llega al
    // limitador arrastrando las ruedas.
    WorldDesc desc = drive_world(Surface::Asphalt, 0.0, 1, GearboxMode::Sequential);
    desc.car_spawn.y = 8.0;
    SimWorld world;
    world.build(desc);
    world.seal();
    double hi = 0.0;
    int airborne = 0;
    for (int s = 0; s < 2 * kStepsPerSecond; ++s) {
        world.step(input(1.0));
        bool any = false;
        for (int i = 0; i < kWheelCount; ++i) {
            any = any || world.car_controller().wheel(i).contact;
        }
        if (any) {
            break;
        }
        ++airborne;
        hi = std::max(hi, rpm(world));
    }
    MESSAGE("cuatro ruedas en el aire ", static_cast<double>(airborne) / kStepsPerSecond,
            " s a fondo en 1ª: rpm máximas ", hi);
    REQUIRE(airborne > kStepsPerSecond);
    CHECK(hi >= 8100.0);
    CHECK(hi <= 8200.0);
    check_lcp(world);
}

TEST_CASE("drivetrain: landing flat out in second with the clutch closed limits the torque and "
          "does not ring") {
    const rally::sim::JoltRuntime runtime;
    const CarData& car = reference_car();
    WorldDesc desc = drive_world(Surface::Asphalt, 50.0 * kKmh, 2, GearboxMode::Sequential);
    desc.car_spawn.y = 0.5;
    SimWorld world;
    world.build(desc);
    world.seal();
    int contact_step = -1;
    double peak = 0.0;
    std::vector<double> rpms;
    for (int s = 0; s < 2 * kStepsPerSecond; ++s) {
        world.step(input(1.0));
        const rally::sim::CarController& c = world.car_controller();
        bool any = false;
        for (int i = 0; i < kWheelCount; ++i) {
            any = any || c.wheel(i).contact;
        }
        if (any && contact_step < 0 && s > 2) {
            contact_step = s;
        }
        if (contact_step >= 0 && s - contact_step < kStepsPerSecond / 2) {
            peak = std::max(peak, std::abs(static_cast<double>(c.drivetrain().clutch_torque)));
            rpms.push_back(rpm(world));
        }
    }
    int changes = 0;
    int last = 0;
    for (std::size_t i = 1; i < rpms.size(); ++i) {
        const double d = rpms[i] - rpms[i - 1];
        const int sign = d >= 0.5 ? 1 : (d <= -0.5 ? -1 : 0);
        if (sign != 0) {
            if (last != 0 && sign != last) {
                ++changes;
            }
            last = sign;
        }
    }
    // Oscilación del tren motriz: el temblor de paso a paso (σ de las rpm respecto a su media
    // móvil de 5 pasos) en la segunda mitad de la ventana, como el criterio 10 mide el final de
    // cada tramo: en la primera, la respuesta la fuerza la suspensión (la trasera llega al tope a
    // los 0,1 s, con 100 kN) y crece con la altura de la caída; si el tren motriz oscilara,
    // seguiría después. Los cambios de signo de dω_e y la σ de toda la ventana, como dato.
    const auto jitter = [&](std::size_t from) {
        double sq = 0.0;
        int count = 0;
        for (std::size_t i = std::max<std::size_t>(from, 2); i + 2 < rpms.size(); ++i) {
            const double mean =
                (rpms[i - 2] + rpms[i - 1] + rpms[i] + rpms[i + 1] + rpms[i + 2]) / 5.0;
            sq += (rpms[i] - mean) * (rpms[i] - mean);
            ++count;
        }
        return std::sqrt(sq / count);
    };
    const double settled = jitter(rpms.size() / 2);
    MESSAGE("aterrizaje a fondo en 2ª desde 0,5 m: par del embrague máximo ", peak,
            " N·m (capacidad ", car.clutch_capacity, "); σ de las rpm sobre la media móvil ",
            settled, " rpm de 0,25 a 0,5 s (", jitter(0), " en toda la ventana); ", changes,
            " cambios de signo de dω_e en 0,5 s (forzados por la suspensión)");
    REQUIRE(contact_step > 0);
    CHECK(peak <= car.clutch_capacity * 1.0001);
    CHECK(settled <= 10.0);
    check_lcp(world);
}

// --- SaveState del tren motriz ---------------------------------------------------------------

namespace {

// Guarda a mitad del guion y comprueba que la continuación restaurada da el mismo estado.
void check_save_restore(const WorldDesc& desc, int save_step, int total, SimInput (*script)(int),
                        const char* what) {
    SimWorld world;
    world.build(desc);
    world.seal();
    for (int s = 0; s < save_step; ++s) {
        world.step(script(s));
    }
    const std::string saved = world.save_state();
    const rally::sim::ControlState controls = world.controls();
    for (int s = save_step; s < total; ++s) {
        world.step(script(s));
    }
    SimWorld restored;
    restored.build(desc);
    restored.seal();
    restored.restore_state(saved, controls);
    for (int s = save_step; s < total; ++s) {
        restored.step(script(s));
    }
    INFO(what);
    CHECK(restored.state_hash() == world.state_hash());
    CHECK(restored.save_state() == world.save_state());
}

SimInput shift_script(int s) {
    // Secuencial: a fondo y sube a 3ª a los 2 s, con la dirección para cargar un autoblocante.
    SimInput in = input(1.0, 0.0, s > 240 ? 0.6 : 0.0);
    if (s == 480) {
        in.buttons = rally::sim::kButtonShiftUp;
    }
    return in;
}

SimInput drift_script(int /*s*/) { return input(0.6, 0.0, 1.0); }

// Medio acelerador desde parado (el embrague se cierra por debajo de las rpm de arranque) y a
// fondo desde el paso 720.
SimInput half_then_full_script(int s) { return input(s < 720 ? 0.5 : 1.0); }

} // namespace

TEST_CASE("drivetrain: SaveState in a shift, a drift hold and a closed clutch restores exactly") {
    const rally::sim::JoltRuntime runtime;
    {
        const WorldDesc desc =
            drive_world(Surface::Gravel, 40.0 * kKmh, 2, GearboxMode::Sequential, 600.0);
        // Paso 488: 8 pasos dentro del cambio de 2ª a 3ª, con presión y el autoblocante.
        SimWorld probe;
        probe.build(desc);
        probe.seal();
        for (int s = 0; s < 488; ++s) {
            probe.step(shift_script(s));
        }
        const DrivetrainOutput& d = probe.car_controller().drivetrain();
        REQUIRE(d.shifting);
        REQUIRE(d.boost > 0.0f);
        check_save_restore(desc, 488, 488 + 240, shift_script, "en mitad del cambio");
    }
    {
        WorldDesc desc = drive_world(Surface::Gravel, 65.0 * kKmh, 2, GearboxMode::Automatic);
        desc.bodies[0].half_x = 400.0f;
        desc.bodies[0].half_z = 400.0f;
        desc.bodies[0].z = 0.0;
        // Primer paso con la espera en derrape en curso; se guarda 60 pasos dentro (la espera
        // llega a sus 180 pasos).
        SimWorld probe;
        probe.build(desc);
        probe.seal();
        int at = -1;
        for (int s = 0; s < 6 * kStepsPerSecond && at < 0; ++s) {
            probe.step(drift_script(s));
            if (probe.car_controller().drivetrain().drift_hold) {
                at = s + 1;
            }
        }
        REQUIRE(at > 0);
        check_save_restore(desc, at + 60, at + 60 + 240, drift_script, "en mitad de la espera");
    }
    {
        // Desde parado (embrague en arranque al construir) con medio acelerador: a los 3 s está
        // cerrado por debajo de las rpm de arranque; después, a fondo, y se guarda 40 pasos
        // más tarde, con el embrague pasando ~140 N·m. Si el modo no se guardara, el restaurado
        // volvería a arranque, que a ~3100 rpm solo muerde ~75 N·m: patinaría.
        const WorldDesc desc =
            drive_world(Surface::Asphalt, 0.0, 1, GearboxMode::Sequential, 2000.0);
        SimWorld probe;
        probe.build(desc);
        probe.seal();
        REQUIRE(probe.car_controller().drivetrain().clutch == rally::sim::ClutchMode::Launch);
        for (int s = 0; s < 760; ++s) {
            probe.step(half_then_full_script(s));
        }
        const DrivetrainOutput& d = probe.car_controller().drivetrain();
        REQUIRE(d.clutch == rally::sim::ClutchMode::Closed);
        REQUIRE(rpm(probe) < 4000.0);
        REQUIRE(d.clutch_torque > 100.0f);
        check_save_restore(desc, 760, 760 + 240, half_then_full_script, "con el embrague cerrado");
    }
}

// --- LCP -------------------------------------------------------------------------------------

TEST_CASE("drivetrain: the LCP sticks within the box, slips at the box and never reverses") {
    using rally::sim::DriveSystem;
    using rally::sim::RowState;
    const float h = 1.0f / 960.0f;
    // Motor (0,15 kg·m²) y una rueda (1,2) unidos por el embrague con G = 1: pegado.
    DriveSystem s;
    s.inv_mass = {1.0f / 0.15f, 1.0f / 1.2f, 1.0f, 1.0f, 1.0f};
    s.velocity = {100.0f, 90.0f, 0.0f, 0.0f, 0.0f};
    s.jacobian[0] = {1.0f, -1.0f, 0.0f, 0.0f, 0.0f};
    s.active[0] = true;
    s.cap[0] = h * 1.0e6f;
    std::array<RowState, rally::sim::kDriveRows> rows{};
    rally::sim::DriveSolution sol = rally::sim::solve_drive(s, rows);
    CHECK(sol.converged);
    CHECK(rows[0] == RowState::Stick);
    // Velocidad común: la media ponderada por inercias.
    const double common = (0.15 * 100.0 + 1.2 * 90.0) / 1.35;
    CHECK(sol.velocity[0] == doctest::Approx(common).epsilon(1e-5));
    CHECK(sol.velocity[1] == doctest::Approx(common).epsilon(1e-5));
    // Con poca capacidad: desliza con el impulso de la caja y no se cruzan.
    s.cap[0] = h * 50.0f;
    rows = {};
    sol = rally::sim::solve_drive(s, rows);
    CHECK(rows[0] == RowState::SlipNegative);
    CHECK(sol.impulse[0] == doctest::Approx(-h * 50.0f));
    CHECK(sol.velocity[0] > sol.velocity[1]);
    // Viscoacoplador solo: Δω' = Δω*/(1 + h·c·(1/I_1 + 1/I_2)), mismo signo.
    DriveSystem v;
    v.inv_mass = {1.0f, 1.0f / 1.2f, 1.0f / 1.2f, 1.0f / 1.2f, 1.0f / 1.2f};
    v.velocity = {0.0f, 50.0f, 50.0f, 40.0f, 40.0f};
    v.jacobian[1] = {0.0f, 0.5f, 0.5f, -0.5f, -0.5f};
    v.active[1] = true;
    const float c = 1.0e5f; // muy rígido
    v.soft[1] = 1.0f / (h * c);
    rows = {};
    sol = rally::sim::solve_drive(v, rows);
    const double dw =
        0.5 * (sol.velocity[1] + sol.velocity[2]) - 0.5 * (sol.velocity[3] + sol.velocity[4]);
    // Inercias de cada eje: 2 × 1,2.
    const double expected = 10.0 / (1.0 + h * c * (1.0 / 2.4 + 1.0 / 2.4));
    CHECK(dw == doctest::Approx(expected).epsilon(1e-3));
    CHECK(dw > 0.0);
    // Filas dependientes: las dos ruedas traseras frenadas y su autoblocante, todo pegado.
    DriveSystem d;
    d.inv_mass = {1.0f, 1.0f / 1.2f, 1.0f / 1.2f, 1.0f / 1.2f, 1.0f / 1.2f};
    d.velocity = {0.0f, 0.0f, 0.0f, 0.3f, 0.2f};
    d.jacobian[3] = {0.0f, 0.0f, 0.0f, 1.0f, -1.0f};
    d.jacobian[6] = {0.0f, 0.0f, 0.0f, 1.0f, 0.0f};
    d.jacobian[7] = {0.0f, 0.0f, 0.0f, 0.0f, 1.0f};
    for (const int k : {3, 6, 7}) {
        d.active[static_cast<std::size_t>(k)] = true;
        d.cap[static_cast<std::size_t>(k)] = h * 1500.0f;
    }
    rows = {};
    sol = rally::sim::solve_drive(d, rows);
    CHECK(sol.converged);
    CHECK(std::abs(sol.velocity[3]) < 1e-4);
    CHECK(std::abs(sol.velocity[4]) < 1e-4);
}

TEST_CASE("drivetrain: a single braked wheel through the LCP spins like step_tire") {
    // La rueda sola, sin tren motriz: predict_tire + LCP con solo su fila de freno + finish_tire
    // frente a step_tire (Coulomb), en varias velocidades, cargas y frenos.
    const CarData& car = reference_car();
    const float h = 1.0f / 960.0f;
    double worst = 0.0;
    for (const float load : {0.0f, 3000.0f}) {
        for (const float vx : {0.0f, 0.3f, 10.0f, 30.0f}) {
            for (const float stop : {0.0f, 50.0f, 2000.0f}) {
                rally::sim::TireInput in;
                in.load = load;
                in.surface = Surface::Gravel;
                in.radius = car.wheel_radius;
                in.vx = vx;
                in.vy = 0.5f;
                in.stop_torque = stop;
                rally::sim::WheelDynamics a{vx / car.wheel_radius + 1.0f, 0.001f, -0.002f};
                rally::sim::WheelDynamics b = a;
                for (int i = 0; i < 40; ++i) {
                    rally::sim::step_tire(car, in, h, true, a);
                    const rally::sim::TirePrediction p =
                        rally::sim::predict_tire(car, in, h, true, b);
                    rally::sim::DriveSystem s;
                    s.inv_mass = {1.0f, 1.0f / rally::sim::wheel_effective_inertia(car, in, h, p),
                                  1.0f, 1.0f, 1.0f};
                    s.velocity = {0.0f, b.omega + h * s.inv_mass[1] * (-in.radius * p.fx0), 0.0f,
                                  0.0f, 0.0f};
                    s.jacobian[4] = {0.0f, 1.0f, 0.0f, 0.0f, 0.0f};
                    s.active[4] = stop > 0.0f;
                    s.cap[4] = h * stop;
                    std::array<rally::sim::RowState, rally::sim::kDriveRows> rows{};
                    const rally::sim::DriveSolution sol = rally::sim::solve_drive(s, rows);
                    float omega = sol.velocity[1];
                    if (rows[4] == rally::sim::RowState::Stick) {
                        omega = 0.0f;
                    }
                    rally::sim::finish_tire(car, in, h, p, omega, b);
                    worst = std::max(worst, static_cast<double>(std::abs(a.omega - b.omega)));
                }
            }
        }
    }
    MESSAGE("rueda sola: |Δω| máximo entre step_tire y el LCP ", worst, " rad/s");
    CHECK(worst < 1e-3);
}

namespace {

// Una línea «clave = valor» de un .car de data/cars, sin el comentario ni los espacios, y su
// clave (manejo-1, revisión del plan, cambio 8: no hay utilidad para comparar dos .car y CarData
// no tiene operator==).
struct CarLine {
    std::string key;
    std::string text;
};

std::string data_car_bytes(const std::string& name) {
    std::string bytes;
    std::string error;
    REQUIRE(rally::io::read_file(std::string(RALLY_SOURCE_DIR "/data/cars/") + name + ".car", bytes,
                                 error));
    return bytes;
}

// Las líneas con contenido de un .car, en orden: sin comentarios, sin espacios y sin las vacías.
std::vector<CarLine> car_lines(const std::string& name) {
    const std::string bytes = data_car_bytes(name);
    std::vector<CarLine> lines;
    std::size_t start = 0;
    while (start < bytes.size()) {
        std::size_t end = bytes.find('\n', start);
        if (end == std::string::npos) {
            end = bytes.size();
        }
        std::string line = bytes.substr(start, end - start);
        start = end + 1;
        const std::size_t comment = line.find('#');
        if (comment != std::string::npos) {
            line.resize(comment);
        }
        std::string text;
        for (const char c : line) {
            if (c != ' ' && c != '\t' && c != '\r') {
                text += c;
            }
        }
        if (text.empty()) {
            continue;
        }
        const std::size_t equals = text.find('=');
        lines.push_back(
            {equals == std::string::npos ? std::string{} : text.substr(0, equals), text});
    }
    return lines;
}

// km/h con el motor a `rpm` en la relación total `ratio`.
double kmh_at(const CarData& car, double rpm, double ratio) {
    return rpm * kRpm / ratio * car.wheel_radius / kKmh;
}

} // namespace

// manejo-1, parte 5 (05, 2026-12-01, «Turbo (umbral)»; mensajes/lote-10/manejo-medida-
// respuesta.md §3, parte 5): las variantes del A/B de Lucas son el coche base línea a línea salvo
// sus dos claves (y lo mismo la del alabeo de antes de la parte 4). Con el CarData cargado:
// umbral3000, el turbo empieza en 2ª a 31,9 km/h ± 0,1 (antes, 37,2); marchas_cortas (1ª y 2ª ×
// 1,15), 3000 rpm en 2ª a 27,7 km/h ± 0,1, y un cambio a 6000 rpm de 2ª a 3ª cae por encima del
// umbral del turbo (6000 × 8,2 / 12,65 = 3889 rpm > 3500).
// manejo-2 (lote 11; revisión de la tarea, cambio 7): el coche base de las variantes es ahora
// mid_awd_turbo_lote10.car, la copia del base del lote 10 (su comentario de cabecera no cuenta:
// car_lines quita los comentarios), y el coche nuevo, mid_awd_turbo.car, es el del lote 10 salvo
// el turbo (3000/4500 rpm) y las barras. Los 37,2 km/h, en el del lote 10; los 31,9, en el nuevo.
TEST_CASE("drivetrain: the manejo-1 car variants are mid_awd_turbo except their keys") {
    struct Variant {
        const char* name;
        std::vector<const char*> keys;
    };
    const std::vector<CarLine> base = car_lines("mid_awd_turbo_lote10");
    for (const Variant& v :
         {Variant{"mid_awd_turbo_umbral3000", {"threshold_rpm", "full_rpm"}},
          Variant{"mid_awd_turbo_marchas_cortas", {"gear_1", "gear_2"}},
          Variant{"mid_awd_turbo_alabeo_antes", {"antiroll_front", "antiroll_rear"}},
          Variant{"mid_awd_turbo",
                  {"threshold_rpm", "full_rpm", "antiroll_front", "antiroll_rear"}}}) {
        INFO(v.name);
        const std::vector<CarLine> lines = car_lines(v.name);
        REQUIRE(lines.size() == base.size());
        std::size_t changed = 0;
        for (std::size_t i = 0; i < lines.size(); ++i) {
            INFO(lines[i].text, " frente a ", base[i].text);
            CHECK(lines[i].key == base[i].key);
            if (lines[i].text != base[i].text) {
                ++changed;
                CHECK(std::find_if(v.keys.begin(), v.keys.end(), [&](const char* k) {
                          return lines[i].key == k;
                      }) != v.keys.end());
            }
        }
        CHECK(changed == v.keys.size());
    }
    const auto load = [](const char* name) {
        return rally::sim::load_car_or_abort(data_car_bytes(name), name, rally::sim::CarKeys::Full);
    };
    const CarData today = load("mid_awd_turbo_lote10");
    const CarData threshold = load("mid_awd_turbo_umbral3000");
    const CarData now = load("mid_awd_turbo");
    CHECK(now.boost_threshold_speed == threshold.boost_threshold_speed);
    CHECK(now.boost_full_speed == threshold.boost_full_speed);
    CHECK(std::abs(kmh_at(now, now.boost_threshold_speed / kRpm, now.gear_ratio_2) - 31.9) <= 0.1);
    const double threshold_rpm = threshold.boost_threshold_speed / kRpm;
    CHECK(threshold_rpm == doctest::Approx(3000.0).epsilon(1.0e-4));
    CHECK(threshold.boost_full_speed / kRpm == doctest::Approx(4500.0).epsilon(1.0e-4));
    const double threshold_kmh = kmh_at(threshold, threshold_rpm, threshold.gear_ratio_2);
    CHECK(std::abs(threshold_kmh - 31.9) <= 0.1);
    const double today_kmh = kmh_at(today, today.boost_threshold_speed / kRpm, today.gear_ratio_2);
    CHECK(std::abs(today_kmh - 37.2) <= 0.1);

    const CarData short_gears = load("mid_awd_turbo_marchas_cortas");
    CHECK(short_gears.gear_ratio_1 == doctest::Approx(today.gear_ratio_1 * 1.15).epsilon(1.0e-3));
    CHECK(short_gears.gear_ratio_2 == doctest::Approx(today.gear_ratio_2 * 1.15).epsilon(1.0e-3));
    const double short_kmh = kmh_at(short_gears, 3000.0, short_gears.gear_ratio_2);
    CHECK(std::abs(short_kmh - 27.7) <= 0.1);
    const double after_shift = 6000.0 * short_gears.gear_ratio_3 / short_gears.gear_ratio_2;
    CHECK(after_shift == doctest::Approx(3889.0).epsilon(1.0e-3));
    CHECK(after_shift > short_gears.boost_threshold_speed / kRpm);
    MESSAGE("turbo en 2ª desde ", today_kmh, " km/h en el coche del lote 10 y ", threshold_kmh,
            " km/h con umbral3000 y en el nuevo; marchas_cortas: 3000 rpm en 2ª a ", short_kmh,
            " km/h, y de 2ª a 3ª a 6000 rpm cae a ", after_shift, " rpm");
}
