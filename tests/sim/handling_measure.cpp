// manejo-2 (lote 11), parte 0: medida de las grabaciones de la prueba del lote 10 (2026-12-16) con
// la física de hoy, sin cambiar nada. Lee <carpeta>/perfiles.csv y repite cada grabación que cita
// (solo lectura, en su sitio; revisión de la tarea, cambio 10) con io::replay y un observador:
// - P1 (revisión, cambio 13): cada grabación usada da «hash OK»; las que no, o las que solo tienen
//   la cabecera (menos de 1 s), se excluyen y se cuentan;
// - 0.1, perfiles 01 y 02 (zona, asfalto): pico de balanceo y de su velocidad, reparto delantero de
//   la transferencia lateral en régimen y en transitorio (0,2–0,5 s tras invertir el volante) y
//   sobrepaso de la guiñada tras la inversión;
// - 0.2, perfiles 06 y 07 (horquilla de R 17 de sierra, s 1263,3–1328,7): por paso, entrada
//   (velocidad, marcha), ángulo pedido frente a aplicado, tiempo, velocidad de salida y freno de
//   mano;
// - 0.3, perfiles 08–13 (zona): salidas desde parado (1ª y R) y tras un trompo: tiempo hasta
//   30 km/h en el sentido de la marcha y fracción del tiempo con el control cortando; y las mismas
//   entradas repetidas con el control «no», «bajo» y «alto» (las ayudas de la cabecera cambiadas;
//   esa repetición no compara el hash).
// Las definiciones son de este carril y solo informan (mensajes/manejo-2-plan.md §2). No va en
// ctest: se lanza a mano en Release
// (build/windows-release/tests/sim/Release/rally_handling_measure.exe <carpeta de grabaciones>).

#include "io/recording.h"
#include "io/replay.h"
#include "sim/car_data.h"
#include "sim/jolt_runtime.h"
#include "sim/sim_world.h"
#include "sim/stage_track.h"
#include "sim/steer_assist.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <map>
#include <string>
#include <vector>

namespace {

using rally::sim::kAxisMax;
using rally::sim::kStepsPerSecond;
using rally::sim::SimWorld;
using rally::sim::TractionControl;

constexpr double kPi = 3.14159265358979323846;
constexpr double kDeg = 180.0 / kPi;
constexpr double kG = 9.81;
constexpr double kDt = 1.0 / kStepsPerSecond;
constexpr double kTurnS = 1263.3; // horquilla de R 17 (hairpin_measure.cpp)
constexpr double kExitS = 1328.7;

double roll_deg(const rally::sim::BodyPose& p) {
    const double x = p.qx;
    const double y = p.qy;
    const double z = p.qz;
    const double w = p.qw;
    return std::asin(2 * (x * y + w * z)) * kDeg; // lado derecho arriba > 0 (test_aids.cpp)
}

// Una muestra por paso con lo que usan las medidas.
struct Sample {
    double t = 0.0;
    double x = 0.0;
    double z = 0.0;
    double speed = 0.0;
    double v_forward = 0.0;
    double a_right = 0.0; // g
    double yaw = 0.0;     // rad/s
    double beta = 0.0;    // rad
    double roll = 0.0;    // grados
    double steer = 0.0;   // aplicada [-1, 1]
    double steer_target = 0.0;
    double steer_aided = 0.0;
    double throttle_target = 0.0;
    double brake = 0.0;
    double handbrake = 0.0;
    double cut = 0.0; // N·m
    int gear = 0;
    std::array<double, 4> load{};
    std::array<bool, 4> contact{};
    double s = -1.0; // del tramo; −1 sin tramo
    bool assist_active = false;
};

class Collector final : public rally::io::StepObserver {
public:
    void after_step(const SimWorld& world) override {
        const rally::sim::CarTelemetry& tel = world.telemetry();
        Sample m;
        m.t = static_cast<double>(samples.size() + 1) * kDt;
        m.x = tel.x;
        m.z = tel.z;
        m.speed = tel.speed;
        m.v_forward = tel.v_forward;
        m.a_right = tel.a_right / kG;
        m.yaw = tel.yaw_rate;
        m.beta = tel.beta;
        m.roll = roll_deg(world.car_pose());
        m.steer = tel.steer;
        m.steer_target = static_cast<double>(tel.target.steer) / kAxisMax;
        m.steer_aided = tel.steer_aided;
        m.throttle_target = static_cast<double>(tel.target.throttle) / kAxisMax;
        m.brake = static_cast<double>(tel.target.brake) / kAxisMax;
        m.handbrake = tel.handbrake;
        m.cut = tel.traction_torque_cut;
        m.gear = tel.gear;
        for (std::size_t i = 0; i < 4; ++i) {
            m.load[i] = tel.wheels[i].load;
            m.contact[i] = tel.wheels[i].contact;
        }
        if (world.stage_run() != nullptr) {
            m.s = world.stage_run()->s;
        }
        m.assist_active = tel.assist_active;
        samples.push_back(m);
    }
    std::vector<Sample> samples;
};

// Por encima de 10 m/s, con las cuatro ruedas en el suelo y el balanceo por debajo de 15°: fuera
// de eso son vuelcos, saltos o golpes, no el alabeo de una curva.
bool on_wheels(const Sample& m) {
    return m.speed >= 10.0 && m.contact[0] && m.contact[1] && m.contact[2] && m.contact[3] &&
           std::abs(m.roll) < 15.0;
}

double split_of(const Sample& m) {
    const double front = 0.5 * std::abs(m.load[0] - m.load[1]);
    const double rear = 0.5 * std::abs(m.load[2] - m.load[3]);
    return front + rear > 0.0 ? front / (front + rear) : 0.0;
}

// --- 0.1: alabeo ---------------------------------------------------------------------------------

struct RollStats {
    double roll_peak = 0.0;
    double roll_rate_peak = 0.0; // °/s, diferencia en 0,05 s
    double steady_split = 0.0;
    double roll_a = 0.0; // Σ|balanceo|·|a_lat| en régimen (°·g)
    double a_a = 0.0;    // Σ a_lat² (g²)
    int steady_n = 0;
    double transient_split = 0.0;
    int transient_n = 0;
    double overshoot = 0.0;
    int overshoot_n = 0;
    int reversals = 0;
    double seconds = 0.0;
};

void add_roll(const std::vector<Sample>& v, RollStats& st) {
    const int window = kStepsPerSecond / 20; // 0,05 s
    const int steady_window = static_cast<int>(0.3 * kStepsPerSecond);
    for (std::size_t i = 0; i < v.size(); ++i) {
        const Sample& m = v[i];
        if (!on_wheels(m) || (i >= static_cast<std::size_t>(window) && !on_wheels(v[i - window]))) {
            continue;
        }
        st.seconds += kDt;
        st.roll_peak = std::max(st.roll_peak, std::abs(m.roll));
        if (i >= static_cast<std::size_t>(window)) {
            const double rate = (m.roll - v[i - window].roll) / (window * kDt);
            st.roll_rate_peak = std::max(st.roll_rate_peak, std::abs(rate));
        }
        // Régimen: |a_lat| > 0,3 g y que no cambie más de 0,15 g en los 0,3 s anteriores.
        if (std::abs(m.a_right) > 0.3 && i >= static_cast<std::size_t>(steady_window)) {
            double lo = m.a_right;
            double hi = m.a_right;
            for (std::size_t k = i - steady_window; k < i; ++k) {
                lo = std::min(lo, v[k].a_right);
                hi = std::max(hi, v[k].a_right);
            }
            if (hi - lo < 0.15) {
                st.steady_split += split_of(m);
                st.roll_a += std::abs(m.roll) * std::abs(m.a_right);
                st.a_a += m.a_right * m.a_right;
                ++st.steady_n;
            }
        }
    }
    // Inversiones del volante: la aplicada pasa de < −0,2 a > 0,2 (o al revés) en menos de 0,5 s,
    // por encima de 10 m/s. t0: el cruce del 0.
    const int half = kStepsPerSecond / 2;
    for (std::size_t i = 1; i < v.size(); ++i) {
        if (!on_wheels(v[i]) || (v[i - 1].steer < 0.0) == (v[i].steer < 0.0)) {
            continue;
        }
        const double sign = v[i].steer >= 0.0 ? 1.0 : -1.0;
        bool before = false;
        for (std::size_t k = i >= static_cast<std::size_t>(half) ? i - half : 0; k < i; ++k) {
            before = before || -sign * v[k].steer > 0.2;
        }
        bool after = false;
        for (std::size_t k = i; k < std::min(v.size(), i + half); ++k) {
            after = after || sign * v[k].steer > 0.2;
        }
        if (!before || !after) {
            continue;
        }
        ++st.reversals;
        const std::size_t a = i + static_cast<std::size_t>(0.2 * kStepsPerSecond);
        const std::size_t b = i + static_cast<std::size_t>(0.5 * kStepsPerSecond);
        for (std::size_t k = a; k < std::min(b, v.size()); ++k) {
            if (on_wheels(v[k])) {
                st.transient_split += split_of(v[k]);
                ++st.transient_n;
            }
        }
        // Sobrepaso: si la dirección se queda del lado nuevo 1 s, pico de |r| en [0; 1] s frente a
        // la media de |r| en [0,7; 1] s.
        const std::size_t end = i + static_cast<std::size_t>(1.0 * kStepsPerSecond);
        if (end >= v.size()) {
            continue;
        }
        bool held = true;
        for (std::size_t k = i; k < end && held; ++k) {
            held = sign * v[k].steer > 0.0 && on_wheels(v[k]);
        }
        if (!held) {
            continue;
        }
        double peak = 0.0;
        double late = 0.0;
        int late_n = 0;
        for (std::size_t k = i; k < end; ++k) {
            peak = std::max(peak, std::abs(v[k].yaw));
            if (k >= i + static_cast<std::size_t>(0.7 * kStepsPerSecond)) {
                late += std::abs(v[k].yaw);
                ++late_n;
            }
        }
        if (late > 0.0) {
            st.overshoot += peak / (late / late_n);
            ++st.overshoot_n;
        }
    }
}

// --- 0.2: horquilla ------------------------------------------------------------------------------

struct Passage {
    double entry_kmh = 0.0;
    int entry_gear = 0;
    double seconds = -1.0; // hasta kExitS; −1 si no llega en 15 s
    double exit_kmh = 0.0;
    double min_kmh = 1e9;
    bool handbrake = false;
    double target_inner_deg = 0.0; // medias con la dirección girada (|objetivo| > 0,05)
    double aided_inner_deg = 0.0;
    double applied_inner_deg = 0.0;
    double cut = 0.0; // 1 − |tras la ayuda| / |objetivo| con la ayuda activa
    int cut_n = 0;
    int n = 0;
};

std::vector<Passage> passages(const std::vector<Sample>& v, const rally::sim::CarData& car) {
    std::vector<Passage> out;
    for (std::size_t i = 1; i < v.size(); ++i) {
        if (!(v[i - 1].s >= 0.0 && v[i - 1].s < kTurnS && v[i].s >= kTurnS &&
              v[i].s < kTurnS + 5.0)) {
            continue;
        }
        Passage p;
        p.entry_kmh = v[i].speed * 3.6;
        p.entry_gear = v[i].gear;
        const std::size_t limit = std::min(v.size(), i + 15 * kStepsPerSecond);
        for (std::size_t k = i; k < limit; ++k) {
            const Sample& m = v[k];
            p.min_kmh = std::min(p.min_kmh, m.speed * 3.6);
            p.handbrake = p.handbrake || m.handbrake > 0.5;
            if (std::abs(m.steer_target) > 0.05) {
                const auto inner = [&](double axis) {
                    return rally::sim::wheel_angle_for_axis(car, static_cast<float>(std::abs(axis)),
                                                            false) *
                           kDeg;
                };
                p.target_inner_deg += inner(m.steer_target);
                p.aided_inner_deg += inner(m.steer_aided);
                p.applied_inner_deg += inner(m.steer);
                ++p.n;
                if (m.assist_active) {
                    p.cut += 1.0 - std::abs(m.steer_aided / m.steer_target);
                    ++p.cut_n;
                }
            }
            if (m.s >= kExitS) {
                p.seconds = static_cast<double>(k - i) * kDt;
                p.exit_kmh = m.speed * 3.6;
                break;
            }
            if (m.s < kTurnS - 30.0) {
                break; // recolocado detrás
            }
        }
        if (p.n > 0) {
            p.target_inner_deg /= p.n;
            p.aided_inner_deg /= p.n;
            p.applied_inner_deg /= p.n;
        }
        if (p.cut_n > 0) {
            p.cut /= p.cut_n;
        }
        out.push_back(p);
    }
    return out;
}

// --- 0.3: salidas --------------------------------------------------------------------------------

enum class StartKind : std::uint8_t { First, Reverse, Spin };

struct Start {
    StartKind kind = StartKind::First;
    std::size_t index = 0; // muestra del comienzo
    double t0 = 0.0;
    double seconds = -1.0; // hasta 30 km/h en el sentido de la marcha; −1 si no llega
    double cut_fraction = 0.0;
};

const char* kind_name(StartKind k) {
    return k == StartKind::First ? "1ª parado" : k == StartKind::Reverse ? "R parado" : "trompo";
}

// Lucas pisa el gas antes de engranar y lo mantiene (trazas de 08–13), así que el comienzo no es
// «pisar el gas»: es el primer paso en que se cumple la condición y en el anterior no.
// - Desde parado: 1ª o R, gas > 0,5, |v| < 1 m/s y sin ir contra la marcha (d·v ≥ −0,5 m/s).
// - Tras un trompo: una marcha adelante, gas > 0,5 y el coche hacia atrás a más de 1 m/s.
// Hasta d·v_adelante ≥ 30 km/h, como mucho 10 s; se corta si el gas baja de 0,3 durante 0,5 s o si
// la marcha pasa a N o cambia de sentido (los cambios de marcha del mismo sentido siguen).
StartKind start_condition(const Sample& m, bool& on) {
    const double d = m.gear < 0 ? -1.0 : 1.0;
    on = false;
    if (m.throttle_target <= 0.5 || m.gear == 0) {
        return StartKind::First;
    }
    if ((m.gear == 1 || m.gear == -1) && m.speed < 1.0 && d * m.v_forward >= -0.5) {
        on = true;
        return m.gear == 1 ? StartKind::First : StartKind::Reverse;
    }
    if (m.gear >= 1 && m.v_forward < -1.0) {
        on = true;
        return StartKind::Spin;
    }
    return StartKind::First;
}

std::vector<Start> starts(const std::vector<Sample>& v) {
    std::vector<Start> out;
    std::size_t busy_until = 0;
    for (std::size_t i = 1; i < v.size(); ++i) {
        if (i < busy_until) {
            continue;
        }
        const Sample& m = v[i];
        bool begin = false;
        bool before = false;
        const StartKind kind = start_condition(m, begin);
        start_condition(v[i - 1], before);
        if (!begin || before) {
            continue;
        }
        Start st;
        st.kind = kind;
        st.index = i;
        st.t0 = m.t;
        const double d = m.gear < 0 ? -1.0 : 1.0;
        int lifted = 0;
        int cutting = 0;
        std::size_t k = i;
        const std::size_t limit = std::min(v.size(), i + 10 * kStepsPerSecond);
        for (; k < limit; ++k) {
            lifted = v[k].throttle_target < 0.3 ? lifted + 1 : 0;
            if (lifted > kStepsPerSecond / 2 || v[k].gear * d <= 0) {
                break;
            }
            cutting += v[k].cut > 1.0 ? 1 : 0;
            if (d * v[k].v_forward >= 30.0 / 3.6) {
                st.seconds = static_cast<double>(k - i + 1) * kDt;
                break;
            }
        }
        st.cut_fraction = k > i ? static_cast<double>(cutting) / static_cast<double>(k - i) : 0.0;
        busy_until = k;
        out.push_back(st);
    }
    return out;
}

// --- Lectura y repetición ------------------------------------------------------------------------

struct Run {
    std::string file;
    bool used = false;
    std::string excluded; // motivo
    std::vector<Sample> samples;
    rally::sim::CarData car;
};

bool load_recording(const std::string& path, rally::io::Recording& out, std::string& why) {
    std::string bytes;
    std::string error;
    if (!rally::io::read_file(path, bytes, error)) {
        why = "no se puede leer: " + error;
        return false;
    }
    const rally::io::ParseResult parsed = rally::io::parse(bytes);
    if (!parsed.ok) {
        why = "no se puede leer: " + parsed.error;
        return false;
    }
    out = parsed.recording;
    return true;
}

Run replay_file(const std::string& dir, const std::string& file) {
    Run run;
    run.file = file;
    rally::io::Recording rec;
    if (!load_recording(dir + "/" + file, rec, run.excluded)) {
        return run;
    }
    Collector c;
    const rally::io::ReplayResult r = rally::io::replay(rec, &c);
    if (!r.ran) {
        run.excluded = "no se repite: " + r.problem;
        return run;
    }
    if (r.steps < static_cast<std::uint64_t>(kStepsPerSecond)) {
        run.excluded = "menos de 1 s (" + std::to_string(r.steps) + " pasos)";
        return run;
    }
    if (!r.hash_ok) {
        run.excluded = "sin «hash OK» (" + r.problem + r.warning + ")";
        return run;
    }
    run.used = true;
    run.samples = std::move(c.samples);
    run.car =
        rally::sim::load_car_or_abort(rec.header.car_text, file.c_str(), rally::sim::CarKeys::Full);
    return run;
}

// Las mismas entradas con otro control de tracción (cambiando las ayudas de la cabecera).
std::vector<Sample> replay_with(const std::string& path, TractionControl traction) {
    rally::io::Recording rec;
    std::string why;
    if (!load_recording(path, rec, why) ||
        rec.header.format_version != rally::io::kRecordingFormatVersion) {
        return {};
    }
    rally::sim::WorldDesc desc;
    std::string error;
    if (!rally::io::parse_world(rec.header.world, desc, error, rec.header.format_version)) {
        return {};
    }
    desc.aids.traction = traction;
    rec.header.world = rally::io::serialize_world(desc);
    Collector c;
    const rally::io::ReplayResult r = rally::io::replay(rec, &c);
    return r.ran ? std::move(c.samples) : std::vector<Sample>{};
}

const char* traction_name(TractionControl t) {
    return t == TractionControl::Off ? "no" : t == TractionControl::Low ? "bajo" : "alto";
}

} // namespace

int main(int argc, char** argv) {
    if (argc == 4 && std::string(argv[2]) == "--trace") {
        // Traza cada 0,05 s de una grabación (para ver los gestos de Lucas): t, s, v, v adelante,
        // marcha, gas, freno, freno de mano, β, guiñada, dirección pedida y aplicada, corte.
        const rally::sim::JoltRuntime runtime;
        const Run r = replay_file(argv[1], argv[3]);
        if (!r.used) {
            std::fprintf(stderr, "%s\n", r.excluded.c_str());
            return 1;
        }
        std::puts("t,s,kmh,v_fwd,gear,throttle,brake,handbrake,beta_deg,yaw_dps,steer_target,"
                  "steer,cut,roll,contacts");
        for (std::size_t i = 0; i < r.samples.size(); i += kStepsPerSecond / 20) {
            const Sample& m = r.samples[i];
            const int contacts = m.contact[0] + m.contact[1] + m.contact[2] + m.contact[3];
            std::printf("%.2f,%.1f,%.1f,%.2f,%d,%.2f,%.2f,%.2f,%.1f,%.1f,%.2f,%.2f,%.0f,%.1f,%d\n",
                        m.t, m.s, m.speed * 3.6, m.v_forward, m.gear, m.throttle_target, m.brake,
                        m.handbrake, m.beta * kDeg, m.yaw * kDeg, m.steer_target, m.steer, m.cut,
                        m.roll, contacts);
        }
        return 0;
    }
    if (argc != 2) {
        std::fputs("uso: rally_handling_measure <carpeta de grabaciones con perfiles.csv> "
                   "[--trace <grabación>]\n",
                   stderr);
        return 2;
    }
    const std::string dir = argv[1];
    std::string csv;
    std::string error;
    if (!rally::io::read_file(dir + "/perfiles.csv", csv, error)) {
        std::fprintf(stderr, "no se puede leer perfiles.csv: %s\n", error.c_str());
        return 2;
    }
    // perfil (dos cifras) → grabaciones, en el orden del CSV; solo las del 2026-12-16.
    std::map<std::string, std::vector<std::string>> by_profile;
    std::size_t start = 0;
    while (start < csv.size()) {
        std::size_t end = csv.find('\n', start);
        if (end == std::string::npos) {
            end = csv.size();
        }
        std::string line = csv.substr(start, end - start);
        start = end + 1;
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }
        std::vector<std::string> cols;
        std::size_t a = 0;
        while (true) {
            const std::size_t b = line.find(',', a);
            cols.push_back(line.substr(a, b == std::string::npos ? std::string::npos : b - a));
            if (b == std::string::npos) {
                break;
            }
            a = b + 1;
        }
        if (cols.size() < 3 || cols[1].rfind("20261216-", 0) != 0) {
            continue;
        }
        by_profile[cols[2].substr(0, 2)].push_back(cols[1]);
    }

    const rally::sim::JoltRuntime runtime;
    std::string out;
    char row[600];
    std::map<std::string, std::vector<Run>> runs;
    for (const char* p : {"01", "02", "06", "07", "08", "09", "10", "11", "12", "13"}) {
        int used = 0;
        std::string excluded;
        for (const std::string& file : by_profile[p]) {
            Run r = replay_file(dir, file);
            if (r.used) {
                ++used;
            } else {
                excluded += "    " + file + ": " + r.excluded + "\n";
            }
            runs[p].push_back(std::move(r));
        }
        std::snprintf(row, sizeof(row),
                      "P1, perfil %s: %zu grabaciones, %d usadas, %zu excluidas\n", p,
                      by_profile[p].size(), used, by_profile[p].size() - used);
        out += row + excluded;
    }

    out += "\n0.1, alabeo (asfalto, |v| > 10 m/s):\n";
    for (const char* p : {"01", "02"}) {
        RollStats st;
        for (const Run& r : runs[p]) {
            if (r.used) {
                RollStats one;
                add_roll(r.samples, one);
                if (one.seconds < 1.0) {
                    out += "  " + std::string(p) + " " + r.file + ": sin un segundo útil\n";
                    continue;
                }
                std::snprintf(
                    row, sizeof(row),
                    "  %s %s: %.0f s; balanceo pico %.2f°, velocidad pico %.1f °/s; "
                    "%.2f °/g en régimen; reparto régimen %.3f (%d), transitorio %.3f "
                    "(%d); %d inversiones; sobrepaso de la guiñada %.2f (%d)\n",
                    p, r.file.c_str(), one.seconds, one.roll_peak, one.roll_rate_peak,
                    one.a_a > 0.0 ? one.roll_a / one.a_a : 0.0,
                    one.steady_n > 0 ? one.steady_split / one.steady_n : 0.0, one.steady_n,
                    one.transient_n > 0 ? one.transient_split / one.transient_n : 0.0,
                    one.transient_n, one.reversals,
                    one.overshoot_n > 0 ? one.overshoot / one.overshoot_n : 0.0, one.overshoot_n);
                out += row;
                add_roll(r.samples, st);
            }
        }
        std::snprintf(
            row, sizeof(row),
            "  perfil %s, todas: %.0f s; balanceo pico %.2f°, velocidad pico %.1f °/s; "
            "%.2f °/g en régimen; reparto régimen %.3f (%d muestras), transitorio %.3f "
            "(%d); %d inversiones; sobrepaso de la guiñada %.2f (%d)\n",
            p, st.seconds, st.roll_peak, st.roll_rate_peak, st.a_a > 0.0 ? st.roll_a / st.a_a : 0.0,
            st.steady_n > 0 ? st.steady_split / st.steady_n : 0.0, st.steady_n,
            st.transient_n > 0 ? st.transient_split / st.transient_n : 0.0, st.transient_n,
            st.reversals, st.overshoot_n > 0 ? st.overshoot / st.overshoot_n : 0.0, st.overshoot_n);
        out += row;
    }

    out += "\n0.2, horquilla de R 17 (s 1263,3–1328,7):\n";
    for (const char* p : {"06", "07"}) {
        for (const Run& r : runs[p]) {
            if (!r.used) {
                continue;
            }
            for (const Passage& h : passages(r.samples, r.car)) {
                std::snprintf(row, sizeof(row),
                              "  %s %s: entra a %.1f km/h en %dª; %s; mín. %.1f km/h; %s%.2f s, "
                              "sale a %.1f km/h; rueda interior pedida %.1f°, tras la ayuda "
                              "%.1f°, aplicada %.1f°; recorte medio %.2f (%d pasos)\n",
                              p, r.file.c_str(), h.entry_kmh, h.entry_gear,
                              h.handbrake ? "con freno de mano" : "sin freno de mano", h.min_kmh,
                              h.seconds < 0.0 ? "no llega a la salida; " : "", h.seconds,
                              h.exit_kmh, h.target_inner_deg, h.aided_inner_deg,
                              h.applied_inner_deg, h.cut_n > 0 ? h.cut : 0.0, h.cut_n);
                out += row;
            }
        }
    }

    out += "\n0.3, salidas (hasta 30 km/h en el sentido de la marcha):\n";
    for (const char* p : {"08", "09", "10", "11", "12", "13"}) {
        for (const Run& r : runs[p]) {
            if (!r.used) {
                continue;
            }
            for (const Start& st : starts(r.samples)) {
                std::snprintf(row, sizeof(row),
                              "  %s %s, t %.1f s, %s: %.2f s, cortando el %.0f %% del tiempo\n", p,
                              r.file.c_str(), st.t0, kind_name(st.kind), st.seconds,
                              100.0 * st.cut_fraction);
                out += row;
            }
            // Las mismas entradas con el control «no», «bajo» y «alto». Solo cuenta la salida que
            // empieza en el mismo paso que una original, con posición y velocidad a menos de
            // 0,1 m y 0,1 m/s (revisión del plan, cambio 3): después, el coche se separa.
            const std::vector<Start> original = starts(r.samples);
            out += "    las mismas entradas con el control";
            for (const TractionControl t :
                 {TractionControl::Off, TractionControl::Low, TractionControl::High}) {
                const std::vector<Sample> again = replay_with(dir + "/" + r.file, t);
                std::snprintf(row, sizeof(row), " · %s:", traction_name(t));
                out += row;
                int excluded = 0;
                for (const Start& st : starts(again)) {
                    bool same = false;
                    for (const Start& o : original) {
                        if (o.index == st.index) {
                            const Sample& a = r.samples[o.index];
                            const Sample& b = again[st.index];
                            same = std::hypot(a.x - b.x, a.z - b.z) < 0.1 &&
                                   std::abs(a.speed - b.speed) < 0.1;
                        }
                    }
                    if (!same) {
                        ++excluded;
                        continue;
                    }
                    std::snprintf(row, sizeof(row), " %s t %.1f %.2f s (%.0f %%)",
                                  kind_name(st.kind), st.t0, st.seconds, 100.0 * st.cut_fraction);
                    out += row;
                }
                std::snprintf(row, sizeof(row), " [%d excluidas]", excluded);
                out += row;
            }
            out += "\n";
        }
    }
    std::fputs(out.c_str(), stdout);
    return 0;
}
