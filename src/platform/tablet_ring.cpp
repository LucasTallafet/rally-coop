#include "platform/tablet_ring.h"

#include "platform/action_driver.h"

#include <algorithm>

namespace rally::platform {

TabletRing tablet_ring(const net::TabletState& state, std::uint32_t host_step) {
    TabletRing out;
    if (!state.active) {
        return out;
    }
    game::ActionProgress progress;
    progress.active = true;
    progress.action = state.action;
    progress.phase = state.phase;
    progress.elapsed =
        static_cast<std::int64_t>(host_step) - static_cast<std::int64_t>(state.start);
    progress.total = static_cast<std::int64_t>(state.end) - static_cast<std::int64_t>(state.start);
    const RingState ring = ring_state(progress);
    out.visible = ring.visible;
    out.fraction = ring.fraction;
    out.phase = ring.phase;
    return out;
}

std::uint32_t tablet_ring_step(std::uint32_t estimate, std::uint32_t newest) {
    constexpr std::uint32_t kAhead = 24; // net::kInterpolationDelay * net::kStepRate
    return std::min(estimate, newest + kAhead);
}

std::string tablet_ring_label(const net::TabletState& state) {
    if (!state.active) {
        return "tablet guardada (T la saca)";
    }
    std::string label = state.stowed ? "sacando la tablet" : "guardando la tablet";
    const std::string_view phase = phase_name(state.phase);
    if (!phase.empty()) {
        label += " · ";
        label += phase;
    }
    return label;
}

TabletNotice tablet_notice(const net::TabletState& previous, const net::TabletState& current) {
    TabletNotice notice;
    if (previous.generation != current.generation || current.orders <= previous.orders) {
        return notice;
    }
    notice.news = true;
    notice.kind = current.last_kind;
    notice.result = current.last_result;
    return notice;
}

} // namespace rally::platform
