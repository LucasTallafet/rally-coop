#pragma once

#include "game/actions.h"
#include "net/tablet_wire.h"

#include <cstdint>
#include <string>

namespace rally::platform {

// La ventana del copiloto con la tablet guardada o en movimiento (docs/01 §8: «sin mapa ni
// diales»): solo el anillo de la acción. Puro y sin raylib.
struct TabletRing {
    bool visible = false;
    float fraction = 0.0f; // de la acción entera, en [0, 1]
    game::Phase phase = game::Phase::Waiting;
};

// Con la tablet guardada o con una acción activa no se dibujan mapa, perfil, cinta ni diales.
inline bool tablet_hidden(const net::TabletState& state) { return state.stowed || state.active; }

// `host_step`: el paso estimado del host ahora (el mismo origen que `start` y `end`). Pasa por
// ring_state, el anillo del juego; el paso se resta con signo (antes de `start` da 0).
TabletRing tablet_ring(const net::TabletState& state, std::uint32_t host_step);

// El paso del host con que se dibuja el anillo: la estimación del búfer, sin pasar de `ahead`
// pasos (el retardo de interpolación en uso: Copilot::buffer_info().delay_steps, de 14 a 36)
// por delante del estado más nuevo. Con el host en pausa no llegan estados y el reloj sigue: así
// el anillo se queda quieto.
std::uint32_t tablet_ring_step(std::uint32_t estimate, std::uint32_t newest, int ahead);

// Texto bajo el anillo, nunca vacío: «guardando la tablet · preparar», «sacando la tablet», o
// «tablet guardada (T la saca)» sin acción activa.
std::string tablet_ring_label(const net::TabletState& state);

// Lo que dice el estado nuevo de la tablet respecto al anterior: órdenes nuevas con su último
// resultado. Con otra generación o un estado vacío (primer estado de un mundo o de una conexión)
// es la base y no avisa.
struct TabletNotice {
    bool news = false;
    game::EventKind kind = game::EventKind::Request;
    game::Reject result = game::Reject::Ok;
};
TabletNotice tablet_notice(const net::TabletState& previous, const net::TabletState& current);

} // namespace rally::platform
