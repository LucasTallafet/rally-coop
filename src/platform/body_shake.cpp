#include "platform/body_shake.h"

#include <algorithm>
#include <cmath>

namespace rally::platform {

namespace {

constexpr double kPi = 3.14159265358979323846;

struct Coefficients {
    double b0, b1, b2, a1, a2;
};

// Butterworth de 2.º orden por la transformada bilineal con prewarp.
Coefficients butterworth(double cutoff_hz, bool high) {
    const double k = std::tan(kPi * cutoff_hz * kHeadStep);
    const double q = std::sqrt(0.5);
    const double norm = 1.0 / (1.0 + k / q + k * k);
    Coefficients c{};
    c.b0 = (high ? 1.0 : k * k) * norm;
    c.b1 = (high ? -2.0 : 2.0) * c.b0;
    c.b2 = c.b0;
    c.a1 = 2.0 * (k * k - 1.0) * norm;
    c.a2 = (1.0 - k / q + k * k) * norm;
    return c;
}

// Forma transpuesta II.
template <class State>
double run(State& s, const Coefficients& c, double x) {
    const double y = c.b0 * x + s.z1;
    s.z1 = c.b1 * x - c.a1 * y + s.z2;
    s.z2 = c.b2 * x - c.a2 * y;
    return y;
}

} // namespace

void BodyShake::step(const ShakeInput& input) {
    static const Coefficients hp = butterworth(kShakeHighpass, true);
    static const Coefficients lp = butterworth(kShakeLowpass, false);
    const double clamp = kShakeInputClamp * kHeadGravity;
    // El ojo se queda atrás de la carrocería: sube ella, baja él. Cabeceo > 0 mira hacia arriba:
    // al comprimirse delante, la nariz baja y la cabeza sube.
    const std::array<double, kChannels> in = {-std::clamp(input.up_accel, -clamp, clamp),
                                              -input.pitch_speed, input.roll_speed};
    const std::array<double, kChannels> gain = {kShakeGainUp, kShakeGainPitch, kShakeGainRoll};
    const std::array<double, kChannels> limit = {kShakeLimitUp, kShakeLimitAngle, kShakeLimitAngle};
    std::array<double, kChannels> out{};
    for (std::size_t i = 0; i < kChannels; ++i) {
        const double y = run(low_[i], lp, run(high_[i], hp, in[i]));
        out[i] = soft_limit(gain[i] * y, limit[i]);
    }
    previous_ = current_;
    current_ = {0.0, 0.0, out[0], out[2], out[1]};
}

void BodyShake::reset() {
    high_ = {};
    low_ = {};
    previous_ = {};
    current_ = {};
}

std::optional<HeadOffset> eye_offset(bool head_on, bool blind, bool golden, const HeadOffset& head,
                                     const HeadOffset& shake) {
    if (!head_on) {
        return std::nullopt;
    }
    if (blind || golden) {
        return head;
    }
    return HeadOffset{head.forward + shake.forward, head.right + shake.right, head.up + shake.up,
                      head.roll + shake.roll, head.pitch + shake.pitch};
}

} // namespace rally::platform
