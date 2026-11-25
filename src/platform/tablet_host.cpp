#include "platform/tablet_host.h"

namespace rally::platform {

TabletApplied apply_tablet_toggles(int orders, ActionDriver& actions, io::Recorder* recorder,
                                   net::TabletState& state) {
    TabletApplied out;
    for (int i = 0; i < orders; ++i) {
        ++out.count;
        const game::TabletToggle toggle = game::tablet_toggle(
            actions.table(), actions.tablet_stowed(), actions.copilot_progress());
        out.valid = toggle.valid;
        if (!toggle.valid) {
            state.record(game::EventKind::Request, game::Reject::UnknownAction);
            continue;
        }
        out.kind = toggle.kind;
        out.action = toggle.action;
        out.result = actions.submit(recorder, game::Player::Copilot, toggle.kind, toggle.action);
        state.record(toggle.kind, out.result.reject);
    }
    state.observe(actions.tablet_stowed(), actions.copilot_progress(), actions.now());
    return out;
}

TabletApplied apply_tablet_orders(net::Host& host, ActionDriver& actions, io::Recorder* recorder,
                                  net::TabletState& state) {
    int orders = 0;
    while (host.take_tablet_order()) {
        ++orders;
    }
    // Cada orden se evalúa tras aplicar la anterior: apply_tablet_toggles lo hace una a una.
    const TabletApplied out = apply_tablet_toggles(orders, actions, recorder, state);
    host.publish_tablet(state);
    return out;
}

} // namespace rally::platform
