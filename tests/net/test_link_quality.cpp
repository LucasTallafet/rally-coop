// Medida de la llegada de los estados, búfer de interpolación automático y su limitador (lote 10,
// red-casas). Sin ENet ni reloj: LinkSimulator alimentado a la hora exacta de cada paso (o, donde
// se dice, a la del fotograma, como el copiloto de verdad), así que las cifras salen idénticas en
// cada pasada.

#include "net/buffer_policy.h"
#include "net/protocol.h"
#include "net/state_buffer.h"
#include "new_counter.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <vector>

namespace {

using namespace rally::net;

constexpr double kRadius = 50.0;
constexpr double kSpeed = 20.0;
constexpr double kOmega = kSpeed / kRadius;
constexpr double kSendDelay = 0.005; // s entre el paso del host y el primer byte en el cable

CarState line_state(std::uint32_t step, double v = 20.0) {
    CarState s;
    s.step = step;
    s.x = v * step / 240.0;
    s.vx = static_cast<float>(v);
    return s;
}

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

// Alimenta un búfer con la red simulada a la hora exacta (un tic de 1 ms).
struct ExactFeed {
    StateBuffer buf;
    LinkSimulator link;
    std::uint32_t next_step = 0;
    double t = 0.0;

    ExactFeed(const Impairment& imp, std::uint64_t seed) {
        buf.reset(0);
        link.set(imp, seed);
    }
    void run_to(double end) {
        for (; t <= end; t += 0.001) {
            while (next_step / 240.0 + kSendDelay <= t) {
                link.submit(line_state(next_step), next_step / 240.0 + kSendDelay);
                next_step += 8;
            }
            CarState s;
            double release = 0.0;
            while (link.pop_ready(t, s, release)) {
                buf.push(s, release);
            }
        }
    }
};

double sigma_theory(double half_width_s) { return half_width_s / std::sqrt(3.0); }

} // namespace

TEST_CASE("net_quality: criterion 3, arrival sigma and loss of the simulated network 100/20/1") {
    // «20 ms» de la red simulada es la semiamplitud de una uniforme, no σ: σ = 20/√3.
    const double theory = sigma_theory(0.020);
    ExactFeed feed(Impairment{0.100, 0.020, 0.01}, 20261209);
    std::array<double, 24> sigmas{};
    std::array<double, 24> means{};
    for (int w = 0; w < 24; ++w) {
        const double end = 5.0 * (w + 1);
        feed.run_to(end);
        const LinkQuality q = feed.buf.quality(end);
        REQUIRE(q.valid);
        sigmas[static_cast<std::size_t>(w)] = q.arrival_sigma_s;
        means[static_cast<std::size_t>(w)] = q.arrival_mean_s;
    }
    double sum = 0.0;
    double worst = 0.0;
    for (double s : sigmas) {
        sum += s;
        worst = std::max(worst, std::abs(s - theory) / theory);
    }
    const double mean_sigma = sum / 24.0;
    const BufferStats stats = feed.buf.stats(120.0);
    const double loss =
        static_cast<double>(stats.missing) / static_cast<double>(stats.received + stats.missing);
    double mean_delay = 0.0;
    for (double m : means) {
        mean_delay += m / 24.0;
    }
    std::printf("net_quality: sigma teorica %.2f ms; media de 24 ventanas %.2f ms (%+.1f %%); "
                "peor ventana %.1f %% de la teorica; retraso medio sobre el mas rapido %.1f ms "
                "(no es latencia); perdida de toda la pasada %.2f %% en %llu estados\n",
                theory * 1000.0, mean_sigma * 1000.0, (mean_sigma / theory - 1.0) * 100.0,
                worst * 100.0, mean_delay * 1000.0, loss * 100.0,
                static_cast<unsigned long long>(stats.received + stats.missing));
    CHECK(mean_sigma >= theory * 0.90);
    CHECK(mean_sigma <= theory * 1.10);
    CHECK(worst <= 0.20);
    // Retraso medio sobre el más rápido de la ventana: ≈ 20 ms (media de una uniforme de 40 ms
    // de ancho menos el mínimo); sin restar el mínimo saldrían cientos de miles de pasos.
    CHECK(mean_delay >= 0.017);
    CHECK(mean_delay <= 0.022);
    CHECK(loss >= 0.005);
    CHECK(loss <= 0.015);
    // El anillo (256) guarda más de 5 s: sin él no habría ventana.
    CHECK(StateBuffer::kCapacity >= 5 * 30 + 30);
}

TEST_CASE("net_quality: the same inputs and times give the same measure and the same buffer") {
    auto run = [] {
        ExactFeed feed(Impairment{0.100, 0.030, 0.05}, 99);
        DelayController ctl;
        std::vector<double> trace;
        for (int frame = 1; frame <= 60 * 40; ++frame) {
            const double now = frame / 60.0;
            feed.run_to(now);
            const LinkQuality q = feed.buf.quality(now);
            BufferInputs in;
            in.local = false;
            in.impairment = true;
            const BufferTarget t = buffer_target(q, in, ctl.current());
            const double d = ctl.update(now, t.delay_s);
            feed.buf.set_delay(d);
            trace.push_back(q.arrival_sigma_s);
            trace.push_back(q.loss);
            trace.push_back(d);
        }
        return trace;
    };
    const std::vector<double> a = run();
    const std::vector<double> b = run();
    REQUIRE(a.size() == b.size());
    bool same = true;
    for (std::size_t i = 0; i < a.size(); ++i) {
        same = same && a[i] == b[i];
    }
    CHECK(same);
}

TEST_CASE("net_buffer_policy: the formula, the clamp and the modes") {
    CHECK(auto_buffer_s(0.0) == doctest::Approx(0.060));        // 33,3 ms, subido al mínimo
    CHECK(auto_buffer_s(0.0125) == doctest::Approx(0.0833333)); // red simulada de ±20 ms
    CHECK(auto_buffer_s(0.018) == doctest::Approx(0.1053333));  // «media»
    CHECK(auto_buffer_s(0.030) == doctest::Approx(0.150));      // tope
    CHECK(auto_buffer_s(1.0) == doctest::Approx(0.150));

    LinkQuality good;
    good.valid = true;
    good.arrival_sigma_s = 0.0125;
    LinkQuality poor; // sin muestras suficientes

    BufferInputs local;
    local.local = true;
    local.impairment = false;
    // Local sin red simulada: 100 ms, midan lo que midan.
    BufferTarget t = buffer_target(good, local, 0.130);
    CHECK(t.mode == BufferMode::Local);
    CHECK(t.delay_s == doctest::Approx(0.100));

    BufferInputs remote = local;
    remote.local = false;
    t = buffer_target(good, remote, 0.100);
    CHECK(t.mode == BufferMode::Auto);
    CHECK(t.delay_s == doctest::Approx(0.0833333));
    // Local con red simulada: automático.
    BufferInputs sim = local;
    sim.impairment = true;
    CHECK(buffer_target(good, sim, 0.100).mode == BufferMode::Auto);
    // Sin medida válida (arranque): se mantiene el valor.
    t = buffer_target(poor, remote, 0.117);
    CHECK(t.mode == BufferMode::Holding);
    CHECK(t.delay_s == doctest::Approx(0.117));
    // El valor del jugador gana a todo, acotado a 60-150.
    remote.fixed = 0.040;
    CHECK(buffer_target(good, remote, 0.1).delay_s == doctest::Approx(0.060));
    remote.fixed = 0.500;
    CHECK(buffer_target(good, remote, 0.1).delay_s == doctest::Approx(0.150));
    local.fixed = 0.120;
    t = buffer_target(good, local, 0.1);
    CHECK(t.mode == BufferMode::Fixed);
    CHECK(t.delay_s == doctest::Approx(0.120));
}

TEST_CASE("net_buffer_policy: criterion 4, every change goes through the 5 ms per second limiter") {
    constexpr double kMaxPerFrame = kBufferSlewPerSecond / 60.0 + 1e-12;
    DelayController ctl;
    double now = 0.0;
    double prev = ctl.current();
    double worst = 0.0;
    auto run = [&](double target, double seconds) {
        for (int i = 0; i < static_cast<int>(seconds * 60.0); ++i) {
            now += 1.0 / 60.0;
            const double d = ctl.update(now, target);
            worst = std::max(worst, std::abs(d - prev));
            prev = d;
            CHECK(d >= kBufferMin - 1e-12);
            CHECK(d <= kBufferMax + 1e-12);
        }
    };
    CHECK(ctl.update(0.0, 0.150) == doctest::Approx(0.100)); // la primera llamada no cambia nada
    run(0.060, 9.0);                                         // 40 ms a 5 ms/s: 8 s
    CHECK(ctl.current() == doctest::Approx(0.060));
    run(0.150, 17.0); // 90 ms: 18 s; a los 17 s aún no
    CHECK(ctl.current() < 0.150);
    run(0.150, 2.0);
    CHECK(ctl.current() == doctest::Approx(0.150));
    // Entrar en «local sin red simulada» (100 ms) o quitar el valor fijo también es gradual.
    run(0.100, 5.0);
    CHECK(ctl.current() == doctest::Approx(0.125));
    run(0.100, 6.0);
    CHECK(ctl.current() == doctest::Approx(0.100));
    CHECK(worst <= kMaxPerFrame);
    // Un fotograma de 10 s no da un salto: dt acotado a 0,5 s (2,5 ms).
    const double before = ctl.current();
    ctl.update(now + 10.0, 0.150);
    CHECK(ctl.current() - before <= 0.0025 + 1e-12);
    std::printf("net_buffer_policy: mayor cambio por fotograma %.4f ms (limite %.4f ms a 60 fps)\n",
                worst * 1000.0, kMaxPerFrame * 1000.0);
}

TEST_CASE("net_quality: regimes without states, with few states, world reset and out of order") {
    StateBuffer buf;
    CHECK_FALSE(buf.quality(10.0).valid); // sin activar
    buf.reset(0);
    LinkQuality q = buf.quality(10.0);
    CHECK_FALSE(q.valid);
    CHECK(q.samples == 0);
    CHECK(q.arrival_sigma_s == 0.0);
    // Arranque: menos de 30 estados (1 s) no dan una medida válida y el búfer se queda en 100.
    for (std::uint32_t i = 0; i < 20; ++i) {
        buf.push(line_state(i * 8), i * 8 / 240.0 + 0.01);
    }
    q = buf.quality(1.0);
    CHECK(q.samples == 20);
    CHECK_FALSE(q.valid);
    BufferInputs remote;
    remote.local = false;
    const BufferTarget t = buffer_target(q, remote, buf.delay_s());
    CHECK(t.mode == BufferMode::Holding);
    CHECK(t.delay_s == doctest::Approx(0.100));
    // Con 30 o más y llegada regular: σ ≈ 0 → 60 ms.
    for (std::uint32_t i = 20; i < 40; ++i) {
        buf.push(line_state(i * 8), i * 8 / 240.0 + 0.01);
    }
    q = buf.quality(1.4);
    CHECK(q.valid);
    CHECK(q.arrival_sigma_s < 1e-9);
    CHECK(buffer_target(q, remote, 0.1).delay_s == doctest::Approx(0.060));
    // Mundo nuevo: la medida se reinicia; el búfer en uso se conserva (la línea es la misma).
    buf.set_delay(0.130);
    buf.reset(1);
    CHECK(buf.quality(1.4).samples == 0);
    CHECK(buf.delay_s() == doctest::Approx(0.130));
    CHECK(buf.delay_steps() == 31);
    // Desordenados: la medida sale del anillo ordenado por paso, no depende del orden de llegada.
    StateBuffer ordered;
    StateBuffer shuffled;
    ordered.reset(0);
    shuffled.reset(0);
    std::vector<std::pair<std::uint32_t, double>> events;
    for (std::uint32_t i = 0; i < 100; ++i) {
        events.emplace_back(i * 8, i * 8 / 240.0 + 0.05 + 0.01 * ((i * 7) % 5));
    }
    for (auto& e : events) {
        ordered.push(line_state(e.first), e.second);
    }
    std::sort(events.begin(), events.end(), [](auto& a, auto& b) { return a.second < b.second; });
    for (auto& e : events) {
        shuffled.push(line_state(e.first), e.second);
    }
    const LinkQuality a = ordered.quality(4.0);
    const LinkQuality b = shuffled.quality(4.0);
    CHECK(a.arrival_sigma_s == b.arrival_sigma_s);
    CHECK(a.arrival_mean_s == b.arrival_mean_s);
    CHECK(a.loss == b.loss);
    CHECK(a.arrival_sigma_s > 0.0);
}

TEST_CASE("net_quality: a burst of 10 lost states shows in the window loss and leaves with it") {
    StateBuffer buf;
    buf.reset(0);
    for (std::uint32_t i = 0; i < 160; ++i) {
        if (i >= 60 && i < 70) {
            continue; // rafaga
        }
        buf.push(line_state(i * 8), i * 8 / 240.0 + 0.01);
    }
    // Ventana de 5 s que acaba en la llegada del último (5,3 s): 150 estados, 10 de ellos perdidos.
    const LinkQuality q = buf.quality(160 * 8 / 240.0 + 0.01);
    CHECK(std::abs(q.loss - 10.0 / 160.0) < 0.005);
    // 5 s después de la ráfaga ya no está en la ventana.
    const LinkQuality later = buf.quality(70 * 8 / 240.0 + 0.01 + 5.5);
    CHECK(later.loss == 0.0);
    // Y la cuenta de toda la pasada la conserva.
    CHECK(buf.stats(10.0).missing == 10);
}

TEST_CASE("net_quality: a host pause is a jump in the offset that leaves the window after 5 s") {
    for (double pause : {0.3, 1.0, 3.0}) {
        const double t_pause = 10.0;
        // Hora a la que el host cruza cada paso: a partir de la pausa, `pause` más tarde.
        struct Ev {
            double arrival;
            std::uint32_t step;
        };
        std::vector<Ev> events;
        for (std::uint32_t step = 0; step / 240.0 < 60.0; step += 8) {
            double t = step / 240.0;
            if (t >= t_pause) {
                t += pause;
            }
            events.push_back({t + kSendDelay, step});
        }
        StateBuffer buf;
        buf.reset(0);
        DelayController ctl;
        std::size_t next = 0;
        double sigma_before = -1.0;
        double sigma_peak = 0.0;
        double sigma_after = -1.0;
        double delay_before = 0.0;
        double delay_peak = 0.0;
        for (int frame = 1; frame <= 60 * 55; ++frame) {
            const double now = frame / 60.0;
            while (next < events.size() && events[next].arrival <= now) {
                buf.push(line_state(events[next].step), events[next].arrival);
                ++next;
            }
            const LinkQuality q = buf.quality(now);
            BufferInputs in;
            in.local = false;
            const BufferTarget t = buffer_target(q, in, ctl.current());
            buf.set_delay(ctl.update(now, t.delay_s));
            if (std::abs(now - (t_pause - 0.5)) < 0.01) {
                sigma_before = q.arrival_sigma_s;
                delay_before = ctl.current();
            }
            if (now > t_pause) {
                sigma_peak = std::max(sigma_peak, q.arrival_sigma_s);
                delay_peak = std::max(delay_peak, ctl.current());
            }
            // Pasada la ventana de 5 s y un margen de 0,6 s desde que se reanudó.
            if (std::abs(now - (t_pause + pause + 5.6)) < 0.01) {
                sigma_after = q.arrival_sigma_s;
            }
        }
        std::printf("net_quality: pausa del host %.1f s: sigma antes %.2f ms, pico %.0f ms, "
                    "5,6 s despues de reanudar %.2f ms; el buffer pasa de %.0f ms a %.0f ms "
                    "como mucho (limitador de 5 ms/s)\n",
                    pause, sigma_before * 1000.0, sigma_peak * 1000.0, sigma_after * 1000.0,
                    delay_before * 1000.0, delay_peak * 1000.0);
        CHECK(sigma_before >= 0.0);
        CHECK(sigma_before < 0.001);
        CHECK(sigma_after >= 0.0);
        CHECK(sigma_after < 0.001); // el salto no se queda como «variación»
        CHECK(sigma_peak > sigma_before);
        // Como mucho, lo que deja subir el limitador en el tiempo que el salto está en la ventana.
        CHECK(delay_peak - delay_before <= kBufferSlewPerSecond * (5.0 + pause + 1.0));
    }
}

namespace {

struct LoopResult {
    double worst_interp = 0.0;
    double worst_extrap = 0.0;
    int interp = 0;
    int extrap = 0;
    int extrap_settled = 0; // extrapolando a partir de los 10 s
    int settled = 0;
    double min_delay = 1e9, max_delay = 0.0, final_delay = 0.0;
    double max_slew = 0.0;
};

// El copiloto de verdad: por fotograma (60 Hz) los estados que ya salieron del host entran en la
// red simulada a la hora del fotograma (el reloj de ENet se atiende una vez por fotograma), se
// recogen los que cumplen, se mide, se decide el búfer y se muestrea.
LoopResult closed_loop(const Impairment& imp, std::uint64_t seed, double seconds) {
    StateBuffer buf;
    buf.reset(0);
    LinkSimulator link;
    link.set(imp, seed);
    DelayController ctl;
    LoopResult r;
    std::uint32_t next_step = 0;
    std::vector<std::uint32_t> delivered;
    double prev_delay = ctl.current();
    for (int frame = 0; frame <= static_cast<int>(seconds * 60.0); ++frame) {
        const double now = frame / 60.0;
        while (next_step / 240.0 + kSendDelay <= now) {
            link.submit(circle_state(next_step), now);
            next_step += 8;
        }
        CarState s;
        double release = 0.0;
        while (link.pop_ready(now, s, release)) {
            buf.push(s, release);
            delivered.push_back(s.step);
        }
        const LinkQuality q = buf.quality(now);
        BufferInputs in;
        in.local = false;
        in.impairment = true;
        const BufferTarget t = buffer_target(q, in, ctl.current());
        const double d = ctl.update(now, t.delay_s);
        buf.set_delay(d);
        r.max_slew = std::max(r.max_slew, std::abs(d - prev_delay) * 60.0);
        prev_delay = d;
        r.min_delay = std::min(r.min_delay, d);
        r.max_delay = std::max(r.max_delay, d);
        r.final_delay = d;
        Pose pose;
        if (delivered.empty() || !buf.sample(now, pose)) {
            continue;
        }
        const double target = buf.target_step(now);
        const std::uint32_t first = *std::min_element(delivered.begin(), delivered.end());
        if (target < static_cast<double>(first)) {
            continue; // antes del primer estado
        }
        const double theta = kOmega * target / 240.0;
        const double err =
            std::hypot(pose.x - kRadius * std::cos(theta), pose.z - kRadius * std::sin(theta));
        const bool extrap = buf.stats(now).extrapolating;
        if (extrap) {
            r.worst_extrap = std::max(r.worst_extrap, err);
            ++r.extrap;
        } else {
            r.worst_interp = std::max(r.worst_interp, err);
            ++r.interp;
        }
        if (now >= 10.0) {
            ++r.settled;
            r.extrap_settled += extrap ? 1 : 0;
        }
    }
    return r;
}

} // namespace

TEST_CASE(
    "net_quality: criterion 14, the automatic buffer keeps the medium network within 3 and 8 cm") {
    struct Case {
        const char* name;
        Impairment imp;
        std::uint64_t seed;
    };
    const Case cases[] = {
        {"100/30/5 % (la media de Z)", Impairment{0.100, 0.030, 0.05}, 424242},
        {"100/20/1 %", Impairment{0.100, 0.020, 0.01}, 424242},
    };
    for (const Case& c : cases) {
        const LoopResult r = closed_loop(c.imp, c.seed, 60.0);
        std::printf("net_quality: %s, 60 s con el buffer automatico: interpolando %d fotogramas "
                    "(error max %.2f cm), extrapolando %d (error max %.2f cm); desde los 10 s "
                    "extrapola el %.1f %% de los fotogramas; buffer de %.0f a %.0f ms (final %.0f "
                    "ms); mayor cambio %.2f ms/s\n",
                    c.name, r.interp, r.worst_interp * 100.0, r.extrap, r.worst_extrap * 100.0,
                    100.0 * r.extrap_settled / std::max(1, r.settled), r.min_delay * 1000.0,
                    r.max_delay * 1000.0, r.final_delay * 1000.0, r.max_slew * 1000.0);
        CHECK(r.interp > 2000);
        CHECK(r.worst_interp <= 0.03);
        CHECK(r.worst_extrap <= 0.08);
        CHECK(r.max_slew <= kBufferSlewPerSecond + 1e-9);
        CHECK(r.min_delay >= kBufferMin - 1e-12);
        CHECK(r.max_delay <= kBufferMax + 1e-12);
    }
}

TEST_CASE("net_quality: the automatic buffer follows sigma up and down without jumping") {
    // 0-30 s: red simulada de ±45 ms (σ ≈ 26 ms); 30-90 s: sin red simulada y local (100 ms).
    StateBuffer buf;
    buf.reset(0);
    LinkSimulator link;
    link.set(Impairment{0.100, 0.045, 0.0}, 7);
    DelayController ctl;
    std::uint32_t next_step = 0;
    double prev = ctl.current();
    double worst = 0.0;
    double at_30 = 0.0;
    double at_end = 0.0;
    for (int frame = 0; frame <= 60 * 90; ++frame) {
        const double now = frame / 60.0;
        if (frame == 60 * 30) {
            link.set(Impairment{}, 7);
        }
        while (next_step / 240.0 + kSendDelay <= now) {
            link.submit(line_state(next_step), now);
            next_step += 8;
        }
        CarState s;
        double release = 0.0;
        while (link.pop_ready(now, s, release)) {
            buf.push(s, release);
        }
        BufferInputs in;
        in.local = true;
        in.impairment = frame < 60 * 30;
        const BufferTarget t = buffer_target(buf.quality(now), in, ctl.current());
        const double d = ctl.update(now, t.delay_s);
        buf.set_delay(d);
        worst = std::max(worst, std::abs(d - prev) * 60.0);
        prev = d;
        if (frame == 60 * 30) {
            at_30 = d;
        }
        at_end = d;
    }
    std::printf("net_quality: red simulada de +-45 ms: buffer %.0f ms a los 30 s; sin red simulada "
                "y local, %.0f ms a los 90 s; mayor cambio %.2f ms/s\n",
                at_30 * 1000.0, at_end * 1000.0, worst * 1000.0);
    CHECK(at_30 > 0.125); // σ ≈ 26 ms + cuantización → ≈ 140 ms
    CHECK(at_end == doctest::Approx(0.100));
    CHECK(worst <= kBufferSlewPerSecond + 1e-9);
}

TEST_CASE("net_quality: quality, delay and target do not allocate") {
    StateBuffer buf;
    buf.reset(0);
    DelayController ctl;
    const std::uint64_t before = rally::tests::global_new_count();
    double sink = 0.0;
    for (int i = 0; i < 2000; ++i) {
        const std::uint32_t step = static_cast<std::uint32_t>(i) * 8u;
        buf.push(line_state(step), step / 240.0 + 0.01);
        const double now = step / 240.0 + 0.02;
        const LinkQuality q = buf.quality(now);
        BufferInputs in;
        in.local = false;
        const BufferTarget t = buffer_target(q, in, ctl.current());
        buf.set_delay(ctl.update(now, t.delay_s));
        sink += q.arrival_sigma_s + buf.delay_s() + static_cast<double>(buf.delay_steps());
    }
    CHECK(rally::tests::global_new_count() == before);
    CHECK(sink > 0.0);
}

TEST_CASE("net_buffer: the pause threshold is 24 steps whatever the buffer in use") {
    // Un retardo que sube de golpe `jump_steps` pasos a t0: pasado el rato, la ventana de 0,5 s
    // solo tiene llegadas con el retardo nuevo y la de 2 s las dos. Si el mínimo reciente supera
    // al de la ventana en más de 24 pasos se toma el reciente (el host se paró); si no, no. El
    // umbral no depende del búfer: con él, la detección de pausas cambiaría con la red.
    auto estimate = [](double delay_s, double jump_steps) {
        StateBuffer buf;
        buf.reset(0);
        buf.set_delay(delay_s);
        const double t0 = 5.0;
        const double now = t0 + 0.6;
        for (std::uint32_t step = 0; step / 240.0 + 0.005 <= now; step += 8) {
            double arrival = step / 240.0 + 0.005;
            if (arrival > t0) {
                arrival += jump_steps / 240.0;
            }
            if (arrival <= now) {
                buf.push(line_state(step), arrival);
            }
        }
        // paso estimado del host = objetivo + búfer en uso
        return buf.target_step(now) + delay_s * 240.0 - now * 240.0;
    };
    for (double delay : {0.060, 0.100, 0.150}) {
        // Sin pausa: el offset es el del paquete más rápido (llegada·240 − paso = 1,2 pasos).
        CHECK(estimate(delay, 0.0) == doctest::Approx(-1.2).epsilon(1e-6));
        // 18 pasos: por debajo de 24, el mínimo de la ventana manda.
        CHECK(estimate(delay, 18.0) == doctest::Approx(-1.2).epsilon(1e-6));
        // 30 pasos: por encima, manda el reciente.
        CHECK(estimate(delay, 30.0) == doctest::Approx(-31.2).epsilon(1e-6));
    }
}
