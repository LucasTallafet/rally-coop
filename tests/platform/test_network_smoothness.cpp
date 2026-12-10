// Criterio 4 de red-casas-plataforma (lote 10): con la red simulada, la interpolación del coche
// remoto usa el búfer de red-casas y la posición dibujada no salta. Sin ENet ni reloj de pared:
// los estados llegan como en Copilot::service (submit a la hora del fotograma, pop_ready, push con
// la hora de salida), a 59,94 Hz (no es múltiplo de los 30 Hz del envío, así que la cuantización
// al fotograma hace ruido de verdad), con el Δt real de cada fotograma.
//
// Qué se mide en cada fotograma, con el coche en el círculo de R 50 m a 20 m/s:
//   (a) la desviación del avance dibujado: | ‖Δp‖ − v·Δt |. A 20 m/s y 59,94 fps el coche avanza
//       33 cm por fotograma; una cota sobre ‖Δp‖ en bruto no diría nada. La diferencia entre arco
//       y cuerda del círculo es v·Δt·(ωΔt)²/24 ≈ 6·10⁻⁷ m: no cuenta.
//   (b) el salto del paso objetivo: | Δtarget_step − 240·Δt | en pasos (1 paso = 8,3 cm a 20 m/s).
//       Es lo que el copiloto ve como tirón a lo largo de la carretera.
// Y dos relaciones, sin cifras copiadas de red-casas: el búfer en uso está entre kBufferMin y
// kBufferMax, y en modo automático el objetivo es auto_buffer_s(σ de la llegada).

#include "net/buffer_policy.h"
#include "net/protocol.h"
#include "net/state_buffer.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <optional>
#include <vector>

namespace {

using namespace rally::net;

constexpr double kRadius = 50.0;
constexpr double kSpeed = 20.0; // m/s
constexpr double kOmega = kSpeed / kRadius;
constexpr double kSendDelay = 0.005; // s entre el paso del host y el primer byte en el cable
constexpr double kFrame = 1.0 / 59.94;
constexpr double kWarmup = 10.0;    // s sin medir (la medida de la red necesita ~1 s)
constexpr double kTransition = 5.0; // s tras un cambio de la red simulada: se miden aparte

CarState circle_state(std::uint32_t step) {
    const double theta = kOmega * step / 240.0;
    CarState s;
    s.step = step;
    s.x = kRadius * std::cos(theta);
    s.z = kRadius * std::sin(theta);
    s.vx = static_cast<float>(-kSpeed * std::sin(theta));
    s.vz = static_cast<float>(kSpeed * std::cos(theta));
    s.qy = std::sin(-theta / 2.0);
    s.qw = std::cos(theta / 2.0);
    return s;
}

struct Change {
    double at_s = 0.0;
    Impairment impairment;
    std::optional<double> fixed;
};

struct Scenario {
    Impairment impairment;
    std::optional<double> fixed;
    double seconds = 60.0;
    std::vector<Change> changes;
};

struct Series {
    std::vector<double> a;   // m, por fotograma medido
    std::vector<double> b;   // pasos
    std::vector<double> err; // m, error de posición contra el círculo
    int extrapolating = 0;
    double delay_min = 1.0;
    double delay_max = 0.0;
    int relation_failures = 0;
    int relation_checked = 0;
};

struct Summary {
    double max = 0.0;
    double p99 = 0.0;
    double pct_over_1cm = 0.0;
    int frames = 0;
};

Summary summarize(std::vector<double> v, double over) {
    Summary s;
    s.frames = static_cast<int>(v.size());
    if (v.empty()) {
        return s;
    }
    std::sort(v.begin(), v.end());
    s.max = v.back();
    s.p99 = v[static_cast<std::size_t>(0.99 * static_cast<double>(v.size() - 1))];
    const auto above = std::count_if(v.begin(), v.end(), [over](double x) { return x > over; });
    s.pct_over_1cm = 100.0 * static_cast<double>(above) / static_cast<double>(v.size());
    return s;
}

struct Run {
    Series stable;     // fuera de los 5 s tras un cambio
    Series transition; // dentro
    int dropped = 0;
};

Run run(const Scenario& sc, std::uint64_t seed = 20261210) {
    StateBuffer buffer;
    buffer.reset(0);
    LinkSimulator link;
    link.set(sc.impairment, seed);
    DelayController controller;
    Impairment impairment = sc.impairment;
    std::optional<double> fixed = sc.fixed;
    std::size_t next_change = 0;
    double last_change = -1e9;
    std::uint32_t next_step = 0;
    bool have_prev = false;
    Pose prev;
    double prev_target = 0.0;
    double prev_now = 0.0;
    Run out;
    for (int frame = 1; frame * kFrame <= sc.seconds; ++frame) {
        const double now = frame * kFrame;
        while (next_change < sc.changes.size() && sc.changes[next_change].at_s <= now) {
            impairment = sc.changes[next_change].impairment;
            fixed = sc.changes[next_change].fixed;
            link.set(impairment, seed + 1 + next_change);
            last_change = sc.changes[next_change].at_s;
            ++next_change;
        }
        // Como Copilot::service: llega a la hora del fotograma, la red simulada lo retiene.
        while (next_step / 240.0 + kSendDelay <= now) {
            link.submit(circle_state(next_step), now);
            next_step += 8;
        }
        CarState s;
        double release = 0.0;
        while (link.pop_ready(now, s, release)) {
            buffer.push(s, release);
        }
        const LinkQuality quality = buffer.quality(now);
        BufferInputs inputs;
        inputs.local = true; // el copiloto en el mismo PC
        inputs.impairment =
            impairment.delay_s != 0.0 || impairment.jitter_s != 0.0 || impairment.loss != 0.0;
        inputs.fixed = fixed;
        const BufferTarget target = buffer_target(quality, inputs, controller.current());
        const double delay = controller.update(now, target.delay_s);
        buffer.set_delay(delay);

        Pose pose;
        if (!buffer.sample(now, pose)) {
            continue;
        }
        const double target_step = buffer.target_step(now);
        if (have_prev && now >= kWarmup) {
            Series& series = now - last_change < kTransition ? out.transition : out.stable;
            const double dt = now - prev_now;
            const double advance = std::hypot(pose.x - prev.x, pose.z - prev.z);
            series.a.push_back(std::abs(advance - kSpeed * dt));
            series.b.push_back(std::abs((target_step - prev_target) - 240.0 * dt));
            const double theta = kOmega * target_step / 240.0;
            series.err.push_back(
                std::hypot(pose.x - kRadius * std::cos(theta), pose.z - kRadius * std::sin(theta)));
            series.extrapolating += buffer.stats(now).extrapolating ? 1 : 0;
            series.delay_min = std::min(series.delay_min, delay);
            series.delay_max = std::max(series.delay_max, delay);
            ++series.relation_checked;
            bool ok = delay >= kBufferMin - 1e-12 && delay <= kBufferMax + 1e-12;
            if (target.mode == BufferMode::Auto) {
                ok = ok && target.delay_s == auto_buffer_s(quality.arrival_sigma_s);
            }
            series.relation_failures += ok ? 0 : 1;
        }
        have_prev = true;
        prev = pose;
        prev_target = target_step;
        prev_now = now;
    }
    return out;
}

void report(const char* name, const Series& s) {
    const Summary a = summarize(s.a, 0.01);
    const Summary b = summarize(s.b, 1e9);
    const Summary e = summarize(s.err, 1e9);
    std::printf("net_smooth: %-34s %5d fot.  (a) max %6.2f cm p99 %5.2f cm >1cm %5.2f %%   "
                "(b) max %5.2f pasos p99 %4.2f   error abs max %5.2f cm   extrapola %4.1f %%   "
                "bufer %3.0f a %3.0f ms\n",
                name, a.frames, a.max * 100.0, a.p99 * 100.0, a.pct_over_1cm, b.max, b.p99,
                e.max * 100.0,
                s.a.empty() ? 0.0 : 100.0 * s.extrapolating / static_cast<double>(s.a.size()),
                s.delay_min * 1000.0, s.delay_max * 1000.0);
}

void check_relations(const Series& s) {
    CHECK(s.relation_checked > 0);
    CHECK(s.relation_failures == 0);
}

const Impairment kLocal{};
const Impairment kHome{0.100, 0.020, 0.01};   // el del prompt
const Impairment kMedium{0.100, 0.030, 0.05}; // la «media» de Z
const Impairment kBad{0.250, 0.080, 0.20};    // la «mala» de Z

} // namespace

TEST_CASE("network smoothness: the reference, local without simulated network") {
    Scenario sc;
    sc.seconds = 40.0;
    const Run r = run(sc);
    report("local 100 ms (referencia)", r.stable);
    check_relations(r.stable);
    CHECK(r.stable.delay_min == doctest::Approx(kBufferLocal));
    CHECK(r.stable.delay_max == doctest::Approx(kBufferLocal));
    CHECK(r.stable.extrapolating == 0);
}

TEST_CASE("network smoothness: simulated networks, auto against fixed 100 ms") {
    struct Case {
        const char* name;
        Impairment impairment;
    };
    const Case cases[] = {{"100 +- 20 ms, 1 %", kHome},
                          {"media de Z (100 +- 30, 5 %)", kMedium},
                          {"mala de Z (250 +- 80, 20 %)", kBad}};
    Scenario local;
    local.seconds = 60.0;
    const Summary reference = summarize(run(local).stable.a, 0.01);
    for (const Case& c : cases) {
        Scenario sc;
        sc.impairment = c.impairment;
        sc.seconds = 90.0;
        const Run automatic = run(sc);
        sc.fixed = 0.100;
        const Run fixed = run(sc);
        report((std::string(c.name) + " auto").c_str(), automatic.stable);
        report((std::string(c.name) + " fijo 100").c_str(), fixed.stable);
        check_relations(automatic.stable);
        check_relations(fixed.stable);
        const Summary a = summarize(automatic.stable.a, 0.01);
        const Summary fa = summarize(fixed.stable.a, 0.01);
        const Summary ab = summarize(automatic.stable.b, 1e9);
        const Summary fb = summarize(fixed.stable.b, 1e9);
        CHECK(a.frames > 1000);
        const bool is_bad = c.impairment.loss > 0.1;
        if (!is_bad) {
            // (a) se explica por (b): la desviación del avance es el salto del paso objetivo (que
            // es la referencia del reloj de red-casas cambiando) por v/240, más lo que mueve el
            // limitador en el fotograma (5 ms/s · v · Δt = 1,67 mm).
            const double slew_m = kBufferSlewPerSecond * kSpeed * kFrame;
            CHECK(a.max <= ab.max * kSpeed / 240.0 + slew_m + 1e-3);
            CHECK(fa.max <= fb.max * kSpeed / 240.0 + 1e-3);
            // Red de casa y «media»: el salto del paso objetivo no pasa de un fotograma de
            // cuantización (240·Δt = 4,0 pasos), el p99 de la desviación queda en 3 cm (la
            // tolerancia de test_state_buffer.cpp para interpolar) y el error de posición en 8 cm
            // (la de extrapolar). El umbral del máximo es la cuantización, no un valor medido.
            CHECK(ab.max <= 240.0 * kFrame);
            CHECK(fb.max <= 240.0 * kFrame);
            CHECK(a.p99 <= 0.03);
            CHECK(fa.p99 <= 0.03);
            CHECK(summarize(automatic.stable.err, 1e9).max <= 0.08);
            CHECK(summarize(fixed.stable.err, 1e9).max <= 0.08);
        } else {
            // La «mala» es el A/B de Lucas: el automático (150 ms) extrapola menos y se
            // equivoca menos de posición que el fijo de 100 ms.
            CHECK(automatic.stable.extrapolating < fixed.stable.extrapolating);
            CHECK(summarize(automatic.stable.err, 1e9).max < summarize(fixed.stable.err, 1e9).max);
        }
    }
    // La referencia local, en la misma pasada: el mismo máximo por cuantización.
    std::printf("net_smooth: referencia local: (a) max %.2f cm\n", reference.max * 100.0);
    CHECK(reference.max <= 240.0 * kFrame * kSpeed / 240.0 + 1e-3);
}

TEST_CASE("network smoothness: a fixed value changed while driving goes through the limiter") {
    Scenario base;
    base.seconds = 80.0;
    base.fixed = 0.100;
    const Summary reference = summarize(run(base).stable.a, 0.01);
    Scenario sc = base;
    sc.changes.push_back({20.0, kLocal, 0.150});
    sc.changes.push_back({50.0, kLocal, 0.100});
    const Run r = run(sc);
    Series all = r.stable;
    all.a.insert(all.a.end(), r.transition.a.begin(), r.transition.a.end());
    all.b.insert(all.b.end(), r.transition.b.begin(), r.transition.b.end());
    all.err.insert(all.err.end(), r.transition.err.begin(), r.transition.err.end());
    all.delay_min = std::min(r.stable.delay_min, r.transition.delay_min);
    all.delay_max = std::max(r.stable.delay_max, r.transition.delay_max);
    all.relation_failures = r.stable.relation_failures + r.transition.relation_failures;
    all.relation_checked = r.stable.relation_checked + r.transition.relation_checked;
    report("fijo 100 -> 150 -> 100 en marcha", all);
    check_relations(all);
    const Summary a = summarize(all.a, 0.01);
    // El único movimiento nuevo es el del limitador: 5 ms/s · v · Δt = 1,67 mm por fotograma.
    const double slew_m = kBufferSlewPerSecond * kSpeed * kFrame;
    CHECK(a.max <= reference.max + slew_m + 1e-4);
    // Y llegó a los dos valores.
    CHECK(all.delay_min == doctest::Approx(0.100).epsilon(0.001));
    CHECK(all.delay_max == doctest::Approx(0.150).epsilon(0.001));
}

TEST_CASE("network smoothness: the simulated network switched on and off while driving") {
    // Los dos cambios mueven la referencia del reloj del búfer (net/state_buffer.cpp), que es de
    // red-casas: se miden aparte de las fases estables y se informan. La cota es el tope físico
    // del salto: (retardo + jitter) · v.
    for (const Impairment& imp : {kMedium, kBad}) {
        Scenario sc;
        sc.seconds = 100.0;
        sc.changes.push_back({25.0, imp, std::nullopt});
        sc.changes.push_back({60.0, kLocal, std::nullopt});
        const Run r = run(sc);
        report(imp.loss > 0.1 ? "Z mala encendida y apagada: fases"
                              : "Z media encendida y apagada: fases",
               r.stable);
        report(imp.loss > 0.1 ? "Z mala: 5 s tras cada cambio" : "Z media: 5 s tras cada cambio",
               r.transition);
        check_relations(r.stable);
        check_relations(r.transition);
        const Summary t = summarize(r.transition.a, 0.01);
        const Summary tb = summarize(r.transition.b, 1e9);
        const double bound_m = (imp.delay_s + imp.jitter_s) * kSpeed;
        CHECK(t.max <= bound_m);
        CHECK(tb.max <= (imp.delay_s + imp.jitter_s) * 240.0);
    }
}
