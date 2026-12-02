// Sacudida del ojo (lote 8, camara-sacudida): función de transferencia, signos, tope, 30 y 60 fps,
// recolocar, a ciegas y coste.

#include "platform/body_shake.h"
#include "platform/car_feedback.h"
#include "sim/pcg32.h"
#include "sim/sim_input.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>

using namespace rally::platform;

namespace {

constexpr double kPi = 3.14159265358979323846;
constexpr int kRate = 240;
constexpr double kPxPerRad = 1037.0; // 1080p, fovy 55 grados

struct Rms {
    double up = 0.0;    // m
    double pitch = 0.0; // rad
    double roll = 0.0;  // rad
};

enum class Channel { Up, Pitch, Roll };

// Senoide de `rms` (amplitud raíz de 2 x rms) a `hz` en un canal: 1 s de asentamiento y después
// periodos enteros.
Rms sine_rms(Channel ch, double hz, double rms) {
    BodyShake s;
    const double amp = rms * std::sqrt(2.0);
    const int settle = kRate;
    const int periods = std::max(1, static_cast<int>(std::ceil(2.0 * hz)));
    const int steps = static_cast<int>(std::lround(periods * kRate / hz));
    double u2 = 0.0, p2 = 0.0, r2 = 0.0;
    for (int i = 0; i < settle + steps; ++i) {
        const double v = amp * std::sin(2.0 * kPi * hz * i / kRate);
        ShakeInput in;
        (ch == Channel::Up      ? in.up_accel
         : ch == Channel::Pitch ? in.pitch_speed
                                : in.roll_speed) = v;
        s.step(in);
        if (i >= settle) {
            const HeadOffset& c = s.current();
            u2 += c.up * c.up;
            p2 += c.pitch * c.pitch;
            r2 += c.roll * c.roll;
        }
    }
    return {std::sqrt(u2 / steps), std::sqrt(p2 / steps), std::sqrt(r2 / steps)};
}

} // namespace

TEST_CASE("body_shake: transfer table at 0.5, 2, 8 and 20 Hz for 1 m/s2 rms") {
    std::string table =
        "\n| Hz | vertical mm | px interior (0,7 m) | cabeceo grados (0,1 m/s rms) | px |"
        " alabeo grados |\n";
    double mm[4] = {};
    const double freqs[4] = {0.5, 2.0, 8.0, 20.0};
    for (int i = 0; i < 4; ++i) {
        const Rms up = sine_rms(Channel::Up, freqs[i], 1.0);
        const Rms pitch = sine_rms(Channel::Pitch, freqs[i], 0.1);
        const Rms roll = sine_rms(Channel::Roll, freqs[i], 0.1);
        mm[i] = up.up * 1000.0;
        char row[200];
        std::snprintf(row, sizeof(row), "| %.1f | %.3f | %.2f | %.4f | %.2f | %.4f |\n", freqs[i],
                      mm[i], up.up / 0.7 * kPxPerRad, pitch.pitch / kDegree,
                      pitch.pitch * kPxPerRad, roll.roll / kDegree);
        table += row;
    }
    MESSAGE(table);
    CHECK(mm[0] <= 0.1); // a 0,5 Hz no añade nada a la cabeza de hoy
    // Lote 9: la mitad de la ganancia y los topes de ±1 cm y ±0,4° (`05:190`).
    CHECK(kShakeIntensity == 0.5);
    CHECK(kShakeLimitUp == doctest::Approx(0.010));
    CHECK(kShakeLimitAngle <= 0.4 * kDegree + 1e-12);
    CHECK(kShakeLimitAngle >= 0.4 * kDegree - 1e-12);
    CHECK(mm[2] > 1.25); // a 8 Hz: la mitad de los ~3 mm del lote 8 (kShakeIntensity = 0,5)
    CHECK(mm[2] < 2.5);
    CHECK(mm[3] < mm[2]); // el paso bajo
    CHECK(mm[1] < mm[2]); // el paso alto
}

TEST_CASE("body_shake: each channel has the documented sign") {
    BodyShake up;
    for (int i = 0; i < 4; ++i) {
        up.step({10.0, 0.0, 0.0});
    }
    CHECK(up.current().up < 0.0); // la carrocería sube, el ojo baja
    BodyShake pitch;
    for (int i = 0; i < 4; ++i) {
        pitch.step({0.0, 1.0, 0.0}); // compresión delantera: la nariz baja
    }
    CHECK(pitch.current().pitch < 0.0);
    BodyShake roll;
    for (int i = 0; i < 4; ++i) {
        roll.step({0.0, 0.0, 1.0}); // compresión de la derecha: inclina a la derecha
    }
    CHECK(roll.current().roll > 0.0);
}

TEST_CASE("body_shake: still input gives exactly zero") {
    BodyShake s;
    for (int i = 0; i < 1000; ++i) {
        s.step({});
    }
    CHECK(s.current().up == 0.0);
    CHECK(s.current().pitch == 0.0);
    CHECK(s.current().roll == 0.0);
}

TEST_CASE("body_shake: 5 g held 50 ms and 100 g in one step stay inside the soft limits") {
    // Sin el límite suave, 4 g (el recorte) x 1,6 mm/(m/s2) = 63 mm: seis veces el tope.
    CHECK(4.0 * kHeadGravity * kShakeGainUp > 5.0 * kShakeLimitUp);
    BodyShake held;
    double peak = 0.0;
    for (int i = 0; i < 12; ++i) { // 50 ms
        held.step({5.0 * kHeadGravity, 5.0, 5.0});
        peak = std::max(peak, std::abs(held.current().up));
        CHECK(std::isfinite(held.current().up));
    }
    for (int i = 0; i < 2 * kRate; ++i) {
        held.step({});
        CHECK(std::abs(held.current().up) <= kShakeLimitUp);
    }
    CHECK(peak <= kShakeLimitUp);
    BodyShake one;
    double peak1 = 0.0;
    double back_ms = -1.0;
    one.step({100.0 * kHeadGravity, 100.0, -100.0});
    for (int i = 0; i < 2 * kRate; ++i) {
        const HeadOffset& c = one.current();
        peak1 = std::max(peak1, std::abs(c.up));
        CHECK(std::abs(c.up) <= kShakeLimitUp);
        CHECK(std::abs(c.pitch) <= kShakeLimitAngle);
        CHECK(std::abs(c.roll) <= kShakeLimitAngle);
        CHECK(std::isfinite(c.up));
        if (back_ms < 0.0 && i > 2 && std::abs(c.up) < 1e-4) {
            back_ms = i * 1000.0 / kRate;
        }
        one.step({});
    }
    MESSAGE("pico 5 g x 50 ms: ", peak * 1000.0, " mm; 100 g en un paso: ", peak1 * 1000.0,
            " mm; vuelve por debajo de 0,1 mm a los ", back_ms, " ms");
    CHECK(back_ms >= 0.0);
}

TEST_CASE("body_shake: takeoff step, airborne and landing are bounded and settle") {
    BodyShake s;
    double peak = 0.0;
    for (int i = 0; i < 2 * kRate; ++i) { // en el aire: up = -g constante
        s.step({-kHeadGravity, 0.0, 0.0});
        peak = std::max(peak, std::abs(s.current().up));
    }
    CHECK(std::abs(s.current().up) < 1e-4);
    MESSAGE("despegue (escalón a -g): pico ", peak * 1000.0, " mm; en bruto ",
            kShakeGainUp * kHeadGravity * 1000.0, " mm");
    double landing = 0.0;
    for (int i = 0; i < 12; ++i) {
        s.step({3.0 * kHeadGravity, 0.0, 0.0});
        landing = std::max(landing, std::abs(s.current().up));
    }
    MESSAGE("aterrizaje (3 g x 50 ms): pico ", landing * 1000.0, " mm");
    CHECK(landing <= kShakeLimitUp);
}

TEST_CASE("body_shake: 30 and 60 fps give the same shake at the same instants") {
    rally::sim::Pcg32 rng(11, 5);
    ShakeInput inputs[2400];
    for (ShakeInput& in : inputs) {
        in = {(rng.next_float01() - 0.5) * 40.0, (rng.next_float01() - 0.5),
              (rng.next_float01() - 0.5)};
    }
    BodyShake at30;
    BodyShake at60;
    int s30 = 0;
    int s60 = 0;
    for (int frame = 0; frame < 300; ++frame) {
        for (int s = 0; s < 8; ++s) {
            at30.step(inputs[s30++]);
        }
        for (int half = 0; half < 2; ++half) {
            for (int s = 0; s < 4; ++s) {
                at60.step(inputs[s60++]);
            }
        }
        const HeadOffset a = at30.drawn(1.0);
        const HeadOffset b = at60.drawn(1.0);
        REQUIRE(a.up == b.up);
        REQUIRE(a.roll == b.roll);
        REQUIRE(a.pitch == b.pitch);
    }
}

TEST_CASE("body_shake: eye_offset is the head bit for bit when blind, golden, and none when off") {
    const HeadOffset head{-0.0, -0.0, -0.0, -0.0, -0.0};
    const HeadOffset shake{0.0, 0.0, 0.003, 0.001, -0.002};
    CHECK_FALSE(eye_offset(false, false, false, head, shake).has_value());
    CHECK_FALSE(eye_offset(false, true, false, head, shake).has_value());
    for (int mode = 0; mode < 2; ++mode) {
        const auto e = eye_offset(true, mode == 0, mode == 1, head, shake);
        REQUIRE(e.has_value());
        CHECK(std::memcmp(&*e, &head, sizeof(HeadOffset)) == 0); // incluye el signo del cero
    }
    const auto both = eye_offset(true, false, false, head, shake);
    REQUIRE(both.has_value());
    CHECK(both->up == doctest::Approx(0.003));
    CHECK(both->pitch == doctest::Approx(-0.002));
}

namespace {

rally::sim::CarTelemetry tel(float ay) {
    rally::sim::CarTelemetry t{};
    t.ay = ay;
    return t;
}

} // namespace

TEST_CASE("body_shake: it is zero in the step that repositions and in the next one") {
    CarFeedback f;
    const rally::sim::CarData car{};
    f.rebuild(car);
    for (int i = 0; i < 30; ++i) {
        f.step(tel(i % 2 == 0 ? 30.0f : -30.0f), {});
    }
    CHECK(f.shake().current().up != 0.0);
    rally::sim::CarTelemetry reset = tel(40.0f);
    reset.pressed = rally::sim::kButtonReset;
    f.step(reset, {});
    CHECK(f.shake().current().up == 0.0);
    CHECK(f.shake().current().pitch == 0.0);
    f.step(tel(40.0f), {}); // las ruedas vuelven al suelo: entrada 0
    CHECK(f.shake().current().up == 0.0);
    f.step(tel(40.0f), {});
    CHECK(f.shake().current().up != 0.0);
    f.rebuild(car);
    CHECK(f.shake().current().up == 0.0);
    CHECK(f.shake().previous().up == 0.0);
}

TEST_CASE("body_shake: turning F9 on mid-stage changes no state") {
    // La sacudida se integra siempre: F9 solo decide lo que se dibuja.
    CarFeedback a;
    CarFeedback b;
    const rally::sim::CarData car{};
    a.rebuild(car);
    b.rebuild(car);
    for (int i = 0; i < 500; ++i) {
        const rally::sim::CarTelemetry t = tel(static_cast<float>(10.0 * std::sin(i * 0.7)));
        a.step(t, {});
        b.step(t, {});
        const auto ea =
            eye_offset(i > 250, false, false, a.head().drawn(0.5), a.shake().drawn(0.5));
        CHECK(ea.has_value() == (i > 250));
        CHECK(std::memcmp(&a.shake().current(), &b.shake().current(), sizeof(HeadOffset)) == 0);
    }
}

TEST_CASE("body_shake: broadband noise at 0.64 and 3 m/s2 rms, and cost") {
    for (const double target : {0.64, 3.0}) {
        rally::sim::Pcg32 rng(7, 3);
        BodyShake s;
        double sum2 = 0.0;
        int over = 0;
        const int n = 20 * kRate;
        for (int i = 0; i < n; ++i) {
            // Uniforme en [-1, 1] tiene rms 1/raíz de 3.
            const double x = (rng.next_float01() * 2.0 - 1.0) * std::sqrt(3.0) * target;
            s.step({x, 0.0, 0.0});
            if (i >= kRate) {
                sum2 += s.current().up * s.current().up;
                over += std::abs(s.current().up) > 0.5 * kShakeLimitUp ? 1 : 0;
            }
        }
        MESSAGE("ruido ", target, " m/s2 rms: sacudida rms ",
                std::sqrt(sum2 / (n - kRate)) * 1000.0,
                " mm; pasos por encima de 0,5 L: ", 100.0 * over / (n - kRate), " %");
    }
    BodyShake s;
    const int n = 240000;
    const auto t0 = std::chrono::steady_clock::now();
    double sink = 0.0;
    for (int i = 0; i < n; ++i) {
        s.step({std::sin(i * 0.1) * 5.0, 0.1, 0.1});
        sink += s.current().up;
    }
    const double us =
        std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - t0).count() /
        n;
    MESSAGE("coste: ", us, " us por paso, ", 8.0 * us, " us por fotograma a 30 fps (", sink, ")");
}
