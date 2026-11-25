#include "net/tablet_wire.h"

#include "net/wire.h"
#include "sim/check.h"

#include <limits>

namespace rally::net {

void TabletState::observe(bool tablet_stowed, const game::ActionProgress& copilot,
                          std::int64_t now) {
    stowed = tablet_stowed;
    active = copilot.active;
    if (!copilot.active) {
        action = 0;
        phase = game::Phase::Waiting;
        start = 0;
        end = 0;
        return;
    }
    const std::int64_t first = now - copilot.elapsed;
    const std::int64_t last = first + copilot.total;
    constexpr std::int64_t kMax = std::numeric_limits<std::uint32_t>::max();
    RALLY_CHECK(first >= 0 && last >= first && last <= kMax,
                "net: la acción de la tablet no cabe en u32 pasos");
    action = copilot.action;
    phase = copilot.phase;
    start = static_cast<std::uint32_t>(first);
    end = static_cast<std::uint32_t>(last);
}

void TabletState::record(game::EventKind kind, game::Reject result) {
    ++orders;
    last_kind = kind;
    last_result = result;
}

std::string encode_tablet_order(std::uint8_t generation) {
    Out o;
    o.u8(kMsgTabletOrder);
    o.u8(generation);
    return o.take();
}

bool decode_tablet_order(std::span<const std::uint8_t> in, std::uint8_t& generation) {
    In r(in);
    std::uint8_t type = 0;
    return r.u8(type) && type == kMsgTabletOrder && r.u8(generation) && r.at_end();
}

std::string encode_tablet_state(const TabletState& s) {
    Out o;
    o.u8(kMsgTabletState);
    o.u8(s.generation);
    o.u32(s.orders);
    o.u8(static_cast<std::uint8_t>(s.last_kind));
    o.u8(static_cast<std::uint8_t>(s.last_result));
    o.u8(s.stowed ? 1 : 0);
    o.u8(s.active ? 1 : 0);
    o.u8(s.action);
    o.u8(static_cast<std::uint8_t>(s.phase));
    o.u32(s.start);
    o.u32(s.end);
    return o.take();
}

bool decode_tablet_state(std::span<const std::uint8_t> in, TabletState& out) {
    In r(in);
    std::uint8_t type = 0;
    std::uint8_t kind = 0;
    std::uint8_t result = 0;
    std::uint8_t stowed = 0;
    std::uint8_t active = 0;
    std::uint8_t phase = 0;
    TabletState s;
    if (!r.u8(type) || type != kMsgTabletState || !r.u8(s.generation) || !r.u32(s.orders) ||
        !r.u8(kind) || !r.u8(result) || !r.u8(stowed) || !r.u8(active) || !r.u8(s.action) ||
        !r.u8(phase) || !r.u32(s.start) || !r.u32(s.end) || !r.at_end()) {
        return false;
    }
    if (kind > static_cast<std::uint8_t>(game::EventKind::Cancel) ||
        result > static_cast<std::uint8_t>(game::Reject::NothingToCancel) || stowed > 1 ||
        active > 1 || phase > static_cast<std::uint8_t>(game::Phase::Done)) {
        return false;
    }
    if (s.orders == 0 && (kind != 0 || result != 0)) {
        return false;
    }
    if (active == 0 && (s.action != 0 || phase != 0 || s.start != 0 || s.end != 0)) {
        return false;
    }
    if (active == 1 && s.end < s.start) {
        return false;
    }
    s.last_kind = static_cast<game::EventKind>(kind);
    s.last_result = static_cast<game::Reject>(result);
    s.stowed = stowed != 0;
    s.active = active != 0;
    s.phase = static_cast<game::Phase>(phase);
    out = s;
    return true;
}

} // namespace rally::net
