#include "net/buffer_policy.h"

#include "sim/rmath.h"

namespace rally::net {

double auto_buffer_s(double sigma_s) {
    return rmath::clamp(kBufferSigmaFactor * sigma_s + kBufferSendInterval, kBufferMin, kBufferMax);
}

BufferTarget buffer_target(const LinkQuality& quality, const BufferInputs& inputs,
                           double current_s) {
    BufferTarget t;
    if (inputs.fixed.has_value()) {
        t.delay_s = rmath::clamp(*inputs.fixed, kBufferMin, kBufferMax);
        t.mode = BufferMode::Fixed;
    } else if (inputs.local && !inputs.impairment) {
        t.delay_s = kBufferLocal;
        t.mode = BufferMode::Local;
    } else if (quality.valid) {
        t.delay_s = auto_buffer_s(quality.arrival_sigma_s);
        t.mode = BufferMode::Auto;
    } else {
        t.delay_s = current_s;
        t.mode = BufferMode::Holding;
    }
    return t;
}

double DelayController::update(double now_s, double target_s) {
    if (!have_time_) {
        have_time_ = true;
        last_ = now_s;
        return current_;
    }
    const double dt = rmath::clamp(now_s - last_, 0.0, kBufferMaxDt);
    last_ = now_s;
    const double step = kBufferSlewPerSecond * dt;
    current_ += rmath::clamp(target_s - current_, -step, step);
    return current_;
}

} // namespace rally::net
