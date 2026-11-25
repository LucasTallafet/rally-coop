#pragma once

#include "game/actions.h"
#include "io/recording.h"
#include "net/host.h"
#include "net/tablet_wire.h"
#include "platform/action_driver.h"

#include <cstdint>

namespace rally::platform {

// Lo que quedó de aplicar las órdenes «guardar o sacar la tablet» de un fotograma.
struct TabletApplied {
    int count = 0;      // órdenes aplicadas (también las que no pudieron pedirse)
    bool valid = false; // la última se pudo convertir en un evento
    game::EventKind kind = game::EventKind::Request;
    std::uint8_t action = 0;
    game::ApplyResult result; // el de la última, si fue válida
};

// El lado host de la tablet del copiloto (lote 8, conexiones-tablet), sin raylib ni SDL y fuera
// del paso de simulación. Por cada orden del copiloto, en orden: game::tablet_toggle evaluada
// después de aplicar la anterior, ActionDriver::submit como Copilot (graba si `recorder` no es
// nulo) y TabletState::record. Una orden que no puede ni pedirse se anota como (Request,
// UnknownAction). Al final observa la máquina y publica el estado. `state` no se reinicia con el
// mundo: el contador de órdenes solo sube.
TabletApplied apply_tablet_orders(net::Host& host, ActionDriver& actions, io::Recorder* recorder,
                                  net::TabletState& state);

// La misma lógica sin red: aplica `orders` órdenes ya sacadas. La usa apply_tablet_orders y los
// tests.
TabletApplied apply_tablet_toggles(int orders, ActionDriver& actions, io::Recorder* recorder,
                                   net::TabletState& state);

} // namespace rally::platform
