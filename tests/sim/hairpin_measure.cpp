// manejo-medida (lote 10), premisa 3: la horquilla de R 17 a la derecha de sierra (s 1263,3–1328,7,
// de la clotoide de entrada al final de la de salida), guionizada con el coche y las ayudas de
// Lucas en las cuatro pasadas del 27 de noviembre (mid_awd_turbo, ayuda de dirección, secuencial,
// sin ABS, control de tracción bajo, suspensión media). El coche es tests/data/cars/reference.car,
// con la misma física que data/cars/mid_awd_turbo.car (solo cambian cylinders y [cockpit]). Solo
// informa: la ayuda de dirección se ajusta en manejo-1 con estas cifras
// (mensajes/lote-10/manejo-medida-revision.md, cambio 3). No va en ctest: tarda 89 s en Debug
// (revisión de la tarea, cambio 6). Se lanza a mano en Release
// (build/windows-release/tests/sim/Release/rally_hairpin_measure.exe), unos 7 s, y escribe la
// tabla; devuelve 1 si el guion no vale.
// manejo-1 (lote 10; mensajes/lote-10/manejo-medida-respuesta.md §3, parte 3): tres casos más
// sobre la misma salida, cada uno con la ayuda encendida y apagada en la misma pasada: con ABS,
// frenando para llegar al giro a 25–35 km/h, como Lucas; el mismo con un tirón de freno de mano de
// 0,5 s al girar; y el de hoy sin ABS frenando 1 s antes (51 km/h). Escribe «pasa» o «no pasa» por
// criterio (1: sin ABS, recorte medio ≤ 0,25 y rueda interior ≥ 22°; 2: con el freno de mano, el
// recorte no pasa del caso con ABS; 3: con la ayuda, deja la calzada por el mismo lado y a ±5 m de
// s que sin ella, y si sin ella llega a la salida, con ella también) y devuelve 1 si alguno falla
// (revisión de la tarea, cambio 8). El caso de 77 km/h sin pedales solo informa (0,66 antes del
// alabeo; revisión de la tarea, cambio 9).
// manejo-2 (lote 11, parte 3; mensajes/lote-11/manejo-2-revision.md, cambios 2 y 3): casos como
// los de Lucas en la prueba del lote 10, sin y con 0,5 s de freno de mano al girar: sin ABS, 2ª y
// una pulsación a 1ª en s 1275 (como en sus dos pasadas), secuencial, control bajo, suspensión
// media, con data/cars/mid_awd_turbo.car (y reference.car, informado). La dirección la lleva
// StageDriver (el ángulo que pide la trazada, hasta el tope) y los pedales siguen una regla fija,
// la misma con y sin la ayuda: hasta el giro, la velocidad de entrada; del giro al vértice (la s
// de curvatura máxima), los del conductor (frena hasta su velocidad de la curva); desde el
// vértice, gas a fondo. Tiempo de kTurnS a kExitS y velocidad en kExitS, con y sin la ayuda.
// Con el gas a fondo en 1ª el robot trompea o no según décimas de km/h, en los dos sentidos, así
// que la entrada recorre una rejilla de 50 a 66 km/h (Lucas entró a 54,4 y 64,3 en la parte 0.2)
// y el criterio 3.1 compara medianas: con la ayuda, tiempo ≤ 1,02 veces y velocidad de salida ≥
// 0,98 veces las de sin ella, en el peor de los dos gestos (no llegar cuenta como tiempo infinito
// y salida 0). P4 de la revisión: con la ayuda del lote 10 (G = 2), 1,066 × y 0,918 ×.

#include "car_worlds.h"
#include "io/recording.h"
#include "sim/car_data.h"
#include "sim/jolt_runtime.h"
#include "sim/sim_world.h"
#include "sim/stage_track.h"
#include "sim/steer_assist.h"
#include "stage_driver.h"
#include "stage_exits.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <string>

namespace {

using rally::sim::kAxisMax;
using rally::sim::kStepsPerSecond;
using rally::sim::SimInput;
using rally::sim::SimWorld;
using rally::sim::StageTrack;
using rally::sim::WorldDesc;

constexpr double kPi = 3.14159265358979323846;
constexpr double kDeg = 180.0 / kPi;
constexpr double kSpawnS = 1210.0;     // en la recta de 1203–1263
constexpr double kTurnS = 1263.3;      // inicio de la clotoide de entrada
constexpr double kExitS = 1328.7;      // fin de la clotoide de salida
constexpr double kEntryKmh = 80.0;     // las cuatro pasadas: 74,4 / 80,4 / 82,7 / 78,4 km/h
constexpr double kBrakeDecel = 6.5;    // m/s² para situar la frenada (μ 0,72 de la grava)
constexpr double kBrakeSeconds = 1.0;  // la variante frena 1 s antes del giro
constexpr double kAbsTargetKmh = 30.0; // con ABS, frena hasta aquí antes del giro (P3: 25–35)
// Con ABS, la frenada se sitúa con la deceleración medida (de 77,2 a 30 km/h en 1,75 s en la
// grava): con la de 6,5 m/s² llegaba a 30 km/h antes y entraba a 24,5 km/h, fuera de P3.
constexpr double kAbsDecel = 7.5;
constexpr double kHandbrakeSeconds = 0.5;
constexpr double kMaxTurnSeconds = 8.0;

// El de test_stage_sierra.cpp está en el espacio anónimo de otro archivo: no se comparte, y no se
// mueve a common/ por una función de seis líneas.
const StageTrack& sierra() {
    static const StageTrack track = [] {
        StageTrack t;
        const rally::sim::StageParseResult r =
            StageTrack::build(rally::tests::sierra_stage_text(), t);
        RALLY_CHECK(r.ok, "tests: sierra.stage no vale");
        return t;
    }();
    return track;
}

struct Hairpin {
    double entry_kmh = 0.0;     // al girar
    double brake_seconds = 0.0; // de freno antes del giro
    double turn_seconds = 0.0;  // desde el giro hasta el corte
    double min_kmh = 1e9;
    double end_kmh = 0.0;
    double entry_rpm = 0.0;
    // Recorte de la ayuda, 1 − |tras la ayuda|/|objetivo|, con el filtro de analisis.py de
    // diagnostico-manejo: aplicada > 0,1, v adelante > 3 m/s, ayuda activa y |objetivo| > 0,05.
    double cut_mean = -1.0; // −1: ningún paso (ayuda apagada)
    double cut_max = 0.0;
    int cut_samples = 0;
    double inner_deg_mean = 0.0; // ángulo aplicado de la rueda interior
    double inner_deg_max = 0.0;
    double alpha_front_deg = 0.0; // α relajada media de las delanteras, + hacia el giro
    double alpha_rear_deg = 0.0;
    double yaw_mean_dps = 0.0;
    double yaw_max_dps = 0.0;
    double front_load = 0.0; // parte de la carga en el eje delantero
    int samples = 0;
    bool reached_exit = false;
    double exit_t = 0.0; // t en kExitS
    bool left_road = false;
    double left_s = 0.0; // s y t donde el centro sale de la calzada
    double left_t = 0.0;
    double left_kmh = 0.0;     // al dejar la calzada
    double left_seconds = 0.0; // desde el giro
    double max_abs_t = 0.0;
    double end_s = 0.0;
    bool placed = false;       // la pasada recolocó el coche (atajo): la medida se corta ahí
    double approach_kmh = 0.0; // a 1 s del giro (sin frenada) o al empezar a frenar
    // Revisión de la tarea, cambio 8: la media del recorte contando como 0 los pasos con la
    // dirección girada y la ayuda inactiva (sobre `samples`).
    double cut_mean_all = 0.0;
};

enum class Entry : std::uint8_t {
    NoPedals,     // 77 km/h sin pedales
    BrakeNoAbs,   // freno a fondo sin ABS 1 s antes (51 km/h)
    Abs,          // freno a fondo con ABS hasta 30 km/h
    AbsHandbrake, // el anterior, con 0,5 s de freno de mano al girar
};

const char* entry_name(Entry e) {
    switch (e) {
    case Entry::NoPedals:
        return "sin pedales";
    case Entry::BrakeNoAbs:
        return "frenando 1 s antes sin ABS";
    case Entry::Abs:
        return "frenando con ABS hasta 30 km/h";
    case Entry::AbsHandbrake:
        return "con ABS y 0,5 s de freno de mano al girar";
    }
    return "";
}

const char* brake_first_name(Entry e) {
    return e == Entry::NoPedals ? "a 1 s del giro" : "al empezar a frenar";
}

Hairpin run_hairpin(bool assist, Entry entry) {
    const bool brake_first = entry != Entry::NoPedals;
    const bool abs = entry == Entry::Abs || entry == Entry::AbsHandbrake;
    const StageTrack& track = sierra();
    WorldDesc desc;
    desc.stage_text = rally::tests::sierra_stage_text();
    desc.car = true;
    desc.car_data = rally::tests::reference_car();
    desc.car_spawn = rally::sim::stage_spawn(track, kSpawnS, static_cast<float>(kEntryKmh / 3.6));
    // 2ª a mano (la que daría la velocidad, 7527 rpm a 80 km/h): Lucas pasó el vértice en 1ª,
    // 1ª, 2ª y 1ª (curvas.csv). Revisión del plan, cambio 4.
    desc.car_spawn.gear = 2;
    desc.aids.steer_assist = assist;
    desc.aids.gearbox = rally::sim::GearboxMode::Sequential;
    desc.aids.abs = abs;
    desc.aids.traction = rally::sim::TractionControl::Low;
    desc.aids.suspension = rally::sim::SuspensionSetting::Medium;
    SimWorld world;
    world.build(desc);
    world.seal();
    world.set_telemetry(true);

    const double v_entry = kEntryKmh / 3.6;
    const double v_target = kAbsTargetKmh / 3.6;
    const double brake_s =
        abs ? kTurnS - (v_entry * v_entry - v_target * v_target) / (2.0 * kAbsDecel)
            : kTurnS -
                  (v_entry * kBrakeSeconds - 0.5 * kBrakeDecel * kBrakeSeconds * kBrakeSeconds);
    rally::tests::StageDriver driver(track, v_entry);
    const std::int32_t shortcuts = world.stage_run()->shortcuts;
    Hairpin h;
    int brake_steps = 0;
    bool braking = false;
    bool brake_done = false;
    int turn_step = -1;
    double cut_sum = 0.0;
    double cut_all_sum = 0.0;
    double inner_sum = 0.0;
    double af_sum = 0.0;
    double ar_sum = 0.0;
    double yaw_sum = 0.0;
    double front_sum = 0.0;
    const rally::sim::CarData& car = rally::tests::reference_car();
    for (int step = 0; step < 30 * kStepsPerSecond; ++step) {
        const rally::sim::BodyPose pose = world.car_pose();
        const rally::sim::BodyVelocity v = world.car_velocity();
        const double speed = std::hypot(static_cast<double>(v.vx), static_cast<double>(v.vz));
        SimInput in = driver.input(pose, v);
        const double s = driver.s();
        if (turn_step < 0 && s >= kTurnS) {
            turn_step = step;
            h.entry_kmh = speed * 3.6;
            h.brake_seconds = static_cast<double>(brake_steps) / kStepsPerSecond;
            h.entry_rpm = world.car_controller().drivetrain().engine_omega * 30.0 / kPi;
        }
        if (turn_step < 0) {
            in.brake = 0;
            // Sin ABS, 1 s de freno; con ABS, hasta v_target la primera vez (después, sin pedales).
            const bool brake_more = abs ? speed > v_target && !brake_done
                                        : brake_steps < kBrakeSeconds * kStepsPerSecond;
            if (abs && braking && speed <= v_target) {
                brake_done = true;
            }
            if (brake_first && s >= brake_s && brake_more) {
                if (!braking) {
                    h.approach_kmh = speed * 3.6;
                }
                braking = true;
                in.throttle = 0;
                in.brake = kAxisMax;
                ++brake_steps;
            } else if (braking) {
                in.throttle = 0; // tras el segundo de freno, sin pedales hasta el giro
            } else {
                in.throttle = static_cast<std::int16_t>(
                    std::clamp(0.5 * (v_entry - speed), 0.0, 1.0) * kAxisMax);
                if (!brake_first && s >= kTurnS - v_entry) {
                    h.approach_kmh = h.approach_kmh > 0.0 ? h.approach_kmh : speed * 3.6;
                }
            }
        } else {
            in = SimInput{};
            in.steer = kAxisMax; // mando a tope a la derecha, sin pedales
            if (entry == Entry::AbsHandbrake &&
                step - turn_step < kHandbrakeSeconds * kStepsPerSecond) {
                in.buttons = rally::sim::kButtonHandbrake;
            }
        }
        world.step(in);
        if (world.stage_run()->shortcuts != shortcuts) {
            h.placed = true;
            break;
        }
        if (turn_step < 0) {
            if (step >= 10 * kStepsPerSecond) {
                break; // el guion no llega a la curva: h.samples queda en 0
            }
            continue;
        }
        const rally::sim::CarTelemetry& tel = world.telemetry();
        const rally::sim::BodyPose after = world.car_pose();
        const double kmh = static_cast<double>(tel.speed) * 3.6;
        // s y t tras el paso (driver.s()/t() son los del principio del paso siguiente).
        const rally::sim::StageProjection p =
            track.project(after.x, after.z, driver.s() - 20.0, driver.s() + 40.0);
        h.turn_seconds = static_cast<double>(step + 1 - turn_step) / kStepsPerSecond;
        h.min_kmh = std::min(h.min_kmh, kmh);
        h.end_kmh = kmh;
        h.end_s = p.s;
        h.max_abs_t = std::max(h.max_abs_t, std::abs(p.t));
        if (!h.left_road && rally::tests::outside_road_edge(track, after.x, after.z) > 0.0) {
            h.left_road = true;
            h.left_s = p.s;
            h.left_t = p.t;
            h.left_kmh = kmh;
            h.left_seconds = h.turn_seconds;
        }
        // La parte de la curva con la dirección girada (analisis.py, corner_metrics), mientras el
        // coche sigue en la calzada (después, la curva ya no cuenta).
        if (!h.left_road && std::abs(tel.steer) > 0.1f && tel.v_forward > 3.0f) {
            const double target = static_cast<double>(tel.target.steer) / kAxisMax;
            if (tel.assist_active && std::abs(target) > 0.05) {
                const double cut = 1.0 - std::abs(static_cast<double>(tel.steer_aided) / target);
                cut_sum += cut;
                cut_all_sum += cut;
                h.cut_max = std::max(h.cut_max, cut);
                ++h.cut_samples;
            }
            const double inner =
                rally::sim::wheel_angle_for_axis(car, std::abs(tel.steer), false) * kDeg;
            const auto alpha = [&](int i) {
                // Giro a la derecha: + hacia el giro, como analisis.py con d = +1.
                return static_cast<double>(tel.wheels[static_cast<std::size_t>(i)].alpha);
            };
            const double loads = static_cast<double>(tel.wheels[0].load + tel.wheels[1].load +
                                                     tel.wheels[2].load + tel.wheels[3].load);
            inner_sum += inner;
            h.inner_deg_max = std::max(h.inner_deg_max, inner);
            af_sum += 0.5 * (alpha(0) + alpha(1)) * kDeg;
            ar_sum += 0.5 * (alpha(2) + alpha(3)) * kDeg;
            const double yaw = static_cast<double>(tel.yaw_rate) * kDeg;
            yaw_sum += yaw;
            h.yaw_max_dps = std::max(h.yaw_max_dps, yaw);
            front_sum += loads > 0.0
                             ? static_cast<double>(tel.wheels[0].load + tel.wheels[1].load) / loads
                             : 0.0;
            ++h.samples;
        }
        if (p.s >= kExitS) {
            h.reached_exit = true;
            h.exit_t = p.t;
            break;
        }
        if (h.turn_seconds >= kMaxTurnSeconds || tel.speed < 1.0f) {
            break;
        }
    }
    if (h.samples > 0) {
        h.inner_deg_mean = inner_sum / h.samples;
        h.alpha_front_deg = af_sum / h.samples;
        h.alpha_rear_deg = ar_sum / h.samples;
        h.yaw_mean_dps = yaw_sum / h.samples;
        h.front_load = front_sum / h.samples;
        h.cut_mean_all = cut_all_sum / h.samples;
    }
    if (h.cut_samples > 0) {
        h.cut_mean = cut_sum / h.cut_samples;
    }
    return h;
}

// Dónde acaba la curva: 0 llega a la salida, −1 deja la calzada por fuera, +1 por dentro, 2 ni
// lo uno ni lo otro (se para o se acaba el tiempo). Y la s de ese punto.
int outcome(const Hairpin& h) {
    if (h.reached_exit) {
        return 0;
    }
    if (h.left_road) {
        return h.left_t < 0.0 ? -1 : 1;
    }
    return 2;
}

double outcome_s(const Hairpin& h) { return h.left_road ? h.left_s : h.end_s; }

// manejo-2, parte 3: los casos de Lucas.
// Las velocidades de entrada: de 50 a 66 km/h cada 2 (la parte 0.2 midió 64,3 km/h en el perfil 06
// y 54,4 en el 07, las dos en 2ª), y la s a la que Lucas bajó a 1ª en las dos pasadas. Una sola
// entrada no vale: con el gas a fondo en 1ª el robot trompea o no según décimas de km/h, en los
// dos sentidos (54 km/h: 1,48 ×; 64: 0,74 ×), así que se compara la mediana de la rejilla.
constexpr std::array kLucasEntryKmh = {50.0, 52.0, 54.0, 56.0, 58.0, 60.0, 62.0, 64.0, 66.0};
constexpr double kLucasSpawnS = 1225.0; // en la recta, 38 m antes del giro
constexpr double kLucasFirstGearS = 1275.0;
constexpr double kLucasMaxSeconds = 12.0;

const rally::sim::CarData& lucas_car() {
    static const rally::sim::CarData car = [] {
        std::string bytes;
        std::string error;
        RALLY_CHECK(
            rally::io::read_file(RALLY_SOURCE_DIR "/data/cars/mid_awd_turbo.car", bytes, error),
            "tests: no se puede leer data/cars/mid_awd_turbo.car");
        return rally::sim::load_car_or_abort(bytes, "mid_awd_turbo", rally::sim::CarKeys::Full);
    }();
    return car;
}

// La s de curvatura máxima entre kTurnS y kExitS (el vértice de la regla del gas).
double apex_s(const StageTrack& track) {
    double best = kTurnS;
    double curvature = 0.0;
    for (double s = kTurnS; s <= kExitS; s += 0.1) {
        const double k = std::abs(track.pose(s).curvature);
        if (k > curvature) {
            curvature = k;
            best = s;
        }
    }
    return best;
}

struct LucasRun {
    double entry_kmh = 0.0;
    double seconds = -1.0; // de kTurnS a kExitS; −1 si no llega
    double exit_kmh = 0.0;
    double min_kmh = 1e9;
    double cut_mean = 0.0; // recorte medio de la ayuda con la dirección girada y la ayuda activa
    int cut_samples = 0;
    double inner_deg_mean = 0.0;
    int samples = 0;
    bool left_road = false;
    bool placed = false;
};

LucasRun run_lucas(bool assist, bool handbrake, double entry_kmh, const rally::sim::CarData& car) {
    const StageTrack& track = sierra();
    const double apex = apex_s(track);
    const double v_entry = entry_kmh / 3.6;
    WorldDesc desc;
    desc.stage_text = rally::tests::sierra_stage_text();
    desc.car = true;
    desc.car_data = car;
    desc.car_spawn = rally::sim::stage_spawn(track, kLucasSpawnS, static_cast<float>(v_entry));
    desc.car_spawn.gear = 2;
    desc.aids.steer_assist = assist;
    desc.aids.gearbox = rally::sim::GearboxMode::Sequential;
    desc.aids.abs = false;
    desc.aids.traction = rally::sim::TractionControl::Low;
    desc.aids.suspension = rally::sim::SuspensionSetting::Medium;
    SimWorld world;
    world.build(desc);
    world.seal();
    world.set_telemetry(true);
    rally::tests::StageDriver driver(track, v_entry);
    const std::int32_t shortcuts = world.stage_run()->shortcuts;
    LucasRun r;
    bool shifted = false;
    int turn_step = -1;
    double cut_sum = 0.0;
    double inner_sum = 0.0;
    for (int step = 0; step < 20 * kStepsPerSecond; ++step) {
        const rally::sim::BodyPose pose = world.car_pose();
        const rally::sim::BodyVelocity v = world.car_velocity();
        const double speed = std::hypot(static_cast<double>(v.vx), static_cast<double>(v.vz));
        SimInput in = driver.input(pose, v);
        const double s = driver.s();
        if (turn_step < 0 && s >= kTurnS) {
            turn_step = step;
            r.entry_kmh = speed * 3.6;
        }
        if (turn_step < 0) {
            // Hasta el giro, el gas sujeta la velocidad de entrada (la dirección, la del
            // conductor).
            in.brake = 0;
            in.throttle =
                static_cast<std::int16_t>(std::clamp(0.5 * (v_entry - speed), 0.0, 1.0) * kAxisMax);
        } else if (s >= apex) {
            in.brake = 0;
            in.throttle = kAxisMax;
        } else {
            // Del giro al vértice, el gas y el freno del conductor (su velocidad objetivo por la
            // curvatura, √(3 m/s²·R): unos 25 km/h en la horquilla, el mínimo de Lucas es
            // 17,5–29,8 km/h); sin ABS, el freno bloquea como el de Lucas.
            if (handbrake && step - turn_step < kHandbrakeSeconds * kStepsPerSecond) {
                in.buttons = rally::sim::kButtonHandbrake;
            }
        }
        // Una pulsación (un paso) para bajar a 1ª, como Lucas en las dos pasadas de la parte 0.2.
        if (!shifted && s >= kLucasFirstGearS) {
            in.buttons = static_cast<std::uint16_t>(in.buttons | rally::sim::kButtonShiftDown);
            shifted = true;
        }
        world.step(in);
        if (world.stage_run()->shortcuts != shortcuts) {
            r.placed = true;
            break;
        }
        if (turn_step < 0) {
            if (step >= 10 * kStepsPerSecond) {
                break;
            }
            continue;
        }
        const rally::sim::CarTelemetry& tel = world.telemetry();
        const rally::sim::BodyPose after = world.car_pose();
        const rally::sim::StageProjection p =
            track.project(after.x, after.z, driver.s() - 20.0, driver.s() + 40.0);
        const double kmh = static_cast<double>(tel.speed) * 3.6;
        r.min_kmh = std::min(r.min_kmh, kmh);
        if (rally::tests::outside_road_edge(track, after.x, after.z) > 0.0) {
            r.left_road = true;
        }
        if (std::abs(tel.steer) > 0.1f && tel.v_forward > 3.0f) {
            const double target = static_cast<double>(tel.target.steer) / kAxisMax;
            if (tel.assist_active && std::abs(target) > 0.05) {
                cut_sum += 1.0 - std::abs(static_cast<double>(tel.steer_aided) / target);
                ++r.cut_samples;
            }
            inner_sum += rally::sim::wheel_angle_for_axis(car, std::abs(tel.steer), false) * kDeg;
            ++r.samples;
        }
        if (p.s >= kExitS) {
            r.seconds = static_cast<double>(step + 1 - turn_step) / kStepsPerSecond;
            r.exit_kmh = kmh;
            break;
        }
        if (step - turn_step >= kLucasMaxSeconds * kStepsPerSecond || tel.speed < 1.0f) {
            break;
        }
    }
    if (r.cut_samples > 0) {
        r.cut_mean = cut_sum / r.cut_samples;
    }
    if (r.samples > 0) {
        r.inner_deg_mean = inner_sum / r.samples;
    }
    return r;
}

} // namespace

int main() {
    const rally::sim::JoltRuntime runtime;
    bool valid = true;
    bool pass = true;
    std::string table;
    std::string verdicts;
    constexpr std::array kEntries = {Entry::NoPedals, Entry::BrakeNoAbs, Entry::Abs,
                                     Entry::AbsHandbrake};
    std::array<std::array<Hairpin, 2>, kEntries.size()> runs{}; // [caso][0: encendida, 1: apagada]
    for (std::size_t e = 0; e < kEntries.size(); ++e) {
        const Entry entry = kEntries[e];
        for (const bool assist : {true, false}) {
            const Hairpin h = run_hairpin(assist, entry);
            runs[e][assist ? 0 : 1] = h;
            char where[160];
            if (h.reached_exit) {
                std::snprintf(where, sizeof(where), "sale en s 1328,7 con t %.2f m", h.exit_t);
            } else if (h.left_road) {
                std::snprintf(where, sizeof(where),
                              "deja la calzada por %s en s %.1f, t %.2f m, a %.1f km/h y %.2f s "
                              "del giro",
                              h.left_t < 0.0 ? "fuera" : "dentro", h.left_s, h.left_t, h.left_kmh,
                              h.left_seconds);
            } else {
                std::snprintf(where, sizeof(where), "no deja la calzada ni llega a la salida");
            }
            char row[1000];
            std::snprintf(
                row, sizeof(row),
                "ayuda %s, %s: entra a %.1f km/h en 2ª a %.0f rpm (%.1f km/h %s; %.2f s de freno); "
                "%.2f s desde el giro, mín. %.1f km/h, al final %.1f km/h; hasta dejar la calzada: "
                "recorte medio %.2f (máx. %.2f, %d de %d pasos; contando 0 sin la ayuda activa, "
                "%.2f); rueda interior %.1f° de media (máx. %.1f°); α relajada del. %.1f°, tras. "
                "%.1f°; guiñada media %.1f °/s (máx. %.1f); carga delante %.3f; %s; |t| máx. %.1f "
                "m; acaba en s %.1f%s\n",
                assist ? "encendida" : "apagada", entry_name(entry), h.entry_kmh, h.entry_rpm,
                h.approach_kmh, brake_first_name(entry), h.brake_seconds, h.turn_seconds, h.min_kmh,
                h.end_kmh, h.cut_mean, h.cut_max, h.cut_samples, h.samples, h.cut_mean_all,
                h.inner_deg_mean, h.inner_deg_max, h.alpha_front_deg, h.alpha_rear_deg,
                h.yaw_mean_dps, h.yaw_max_dps, h.front_load, where, h.max_abs_t, h.end_s,
                h.placed ? " (recolocado por un atajo)" : "");
            table += row;
            if (entry == Entry::NoPedals && std::abs(h.entry_kmh - kEntryKmh) > 3.0) {
                // El guion vale: entra a la velocidad de las pasadas de Lucas.
                std::fprintf(stderr, "el guion no vale: entra a %.1f km/h\n", h.entry_kmh);
                valid = false;
            }
            if (h.samples == 0) {
                std::fprintf(stderr, "el guion no vale: sin muestras en la curva\n");
                valid = false;
            }
        }
    }
    char line[400];
    const auto verdict = [&](bool ok, const char* text) {
        std::snprintf(line, sizeof(line), "%s: %s\n", ok ? "pasa" : "no pasa", text);
        verdicts += line;
        pass = pass && ok;
    };
    // P3: con ABS entra a 25–35 km/h (la ajusta el carril; no es un criterio).
    for (const std::size_t e : {std::size_t{2}, std::size_t{3}}) {
        const double kmh = runs[e][0].entry_kmh;
        std::snprintf(line, sizeof(line), "P3, %s: entra a %.1f km/h (25–35: %s)\n",
                      entry_name(kEntries[e]), kmh, kmh >= 25.0 && kmh <= 35.0 ? "sí" : "no");
        verdicts += line;
    }
    const Hairpin& no_abs = runs[1][0];
    char text[300];
    std::snprintf(text, sizeof(text),
                  "criterio 1, sin ABS a %.1f km/h: recorte medio %.3f (≤ 0,25) y rueda interior "
                  "%.1f° (≥ 22°)",
                  no_abs.entry_kmh, no_abs.cut_mean, no_abs.inner_deg_mean);
    verdict(no_abs.cut_mean <= 0.25 && no_abs.inner_deg_mean >= 22.0, text);
    std::snprintf(text, sizeof(text),
                  "criterio 2, con el freno de mano: recorte medio %.3f, con ABS sin él %.3f; "
                  "rueda interior %.1f° y %.1f°",
                  runs[3][0].cut_mean, runs[2][0].cut_mean, runs[3][0].inner_deg_mean,
                  runs[2][0].inner_deg_mean);
    verdict(runs[3][0].cut_mean <= runs[2][0].cut_mean, text);
    for (const std::size_t e : {std::size_t{1}, std::size_t{2}, std::size_t{3}}) {
        const Hairpin& on = runs[e][0];
        const Hairpin& off = runs[e][1];
        const bool same = outcome(on) == outcome(off) &&
                          (outcome(on) == 0 || std::abs(outcome_s(on) - outcome_s(off)) <= 5.0);
        std::snprintf(text, sizeof(text),
                      "criterio 3, %s: con la ayuda acaba %d en s %.1f, sin ella %d en s %.1f "
                      "(0 salida, −1 fuera, +1 dentro, 2 ni lo uno ni lo otro)",
                      entry_name(kEntries[e]), outcome(on), outcome_s(on), outcome(off),
                      outcome_s(off));
        verdict(same, text);
    }
    std::snprintf(line, sizeof(line),
                  "informa, sin pedales a 77 km/h: recorte medio %.3f (0,66 antes de manejo-1)\n",
                  runs[0][0].cut_mean);
    verdicts += line;
    // manejo-2, parte 3. Para cada coche, la rejilla de entradas con y sin freno de mano; un caso
    // que no llega a la salida cuenta como tiempo infinito y salida 0 (entra así en la mediana).
    std::string lucas;
    const auto median = [](std::vector<double> x) {
        std::sort(x.begin(), x.end());
        const std::size_t n = x.size();
        return n % 2 == 1 ? x[n / 2] : 0.5 * (x[n / 2 - 1] + x[n / 2]);
    };
    double time_ratio_median = 0.0;
    double exit_ratio_median = 0.0;
    for (const bool reference : {false, true}) {
        const rally::sim::CarData& car = reference ? rally::tests::reference_car() : lucas_car();
        const char* name = reference ? "reference.car" : "mid_awd_turbo.car";
        for (const bool handbrake : {false, true}) {
            std::array<std::vector<double>, 2> seconds;
            std::array<std::vector<double>, 2> exits;
            std::array<int, 2> arrived{};
            std::string cells;
            for (const double entry : kLucasEntryKmh) {
                for (int a = 0; a < 2; ++a) {
                    const LucasRun r = run_lucas(a == 0, handbrake, entry, car);
                    seconds[a].push_back(r.seconds > 0.0 ? r.seconds : 1e9);
                    exits[a].push_back(r.seconds > 0.0 ? r.exit_kmh : 0.0);
                    arrived[a] += r.seconds > 0.0 ? 1 : 0;
                    if (!reference && std::abs(r.entry_kmh - entry) > 3.0) {
                        std::fprintf(stderr, "el guion de Lucas no vale: entra a %.1f km/h\n",
                                     r.entry_kmh);
                        valid = false;
                    }
                    char cell[96];
                    if (r.seconds > 0.0) {
                        std::snprintf(cell, sizeof(cell), "%s%.2f s/%.0f", a == 0 ? " " : " | ",
                                      r.seconds, r.exit_kmh);
                    } else {
                        std::snprintf(cell, sizeof(cell), "%sno llega", a == 0 ? " " : " | ");
                    }
                    cells += a == 0 ? std::string("; ") + std::to_string(static_cast<int>(entry)) +
                                          ":" + cell
                                    : cell;
                }
            }
            const double on_s = median(seconds[0]);
            const double off_s = median(seconds[1]);
            const double on_v = median(exits[0]);
            const double off_v = median(exits[1]);
            const double t_ratio = on_s < 1e8 && off_s < 1e8 ? on_s / off_s : 1e9;
            const double v_ratio = off_v > 0.0 ? on_v / off_v : 0.0;
            if (!reference) {
                time_ratio_median = std::max(time_ratio_median, t_ratio);
                exit_ratio_median = handbrake ? std::min(exit_ratio_median, v_ratio) : v_ratio;
            }
            char row[400];
            std::snprintf(row, sizeof(row),
                          "%s, %s freno de mano: llegan %d/%zu con la ayuda y %d/%zu sin ella; "
                          "mediana %.3f s y %.1f km/h con ella, %.3f s y %.1f km/h sin ella "
                          "(tiempo %.3f ×, salida %.3f ×); por entrada, con | sin "
                          "(s/km/h a la salida)",
                          name, handbrake ? "con" : "sin", arrived[0], seconds[0].size(),
                          arrived[1], seconds[1].size(), on_s, on_v, off_s, off_v, t_ratio,
                          v_ratio);
            lucas += row + cells + "\n";
        }
    }
    std::snprintf(text, sizeof(text),
                  "criterio 3.1 (manejo-2), mid_awd_turbo.car, mediana de la rejilla de 50 a 66 "
                  "km/h: tiempo con la ayuda %.3f × (≤ 1,02) y salida %.3f × (≥ 0,98), en el peor "
                  "de los dos gestos",
                  time_ratio_median, exit_ratio_median);
    verdict(time_ratio_median <= 1.02 && exit_ratio_median >= 0.98, text);
    std::printf(
        "horquilla de R 17 de sierra (s 1263,3), mando a tope a la derecha sin pedales; frente "
        "a las pasadas de Lucas: recorte 0,40 sin pedales en las curvas lentas y 0,43 en las "
        "horquillas, y en la R 17 entera 0,31 / 0,21 / 0,55 / 0,33; α relajada del. 14,9 / 16,1 / "
        "9,4 / 11,8°, tras. 13,9 / 29,3 / 7,5 / 4,6°; carga delante 0,433 / 0,413 / 0,466 / "
        "0,452 (recorte −1: ayuda apagada):\n%s\nmanejo-2, casos de Lucas (2ª y 1ª desde s 1275, "
        "sin ABS, "
        "StageDriver, gas a fondo desde el vértice):\n%s\n%s",
        table.c_str(), lucas.c_str(), verdicts.c_str());
    return valid && pass ? 0 : 1;
}
