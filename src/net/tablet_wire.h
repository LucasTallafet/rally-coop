#pragma once

// Mensajes de la tablet del protocolo 5 (lote 8, tarea tablet-copiloto). Canal fiable (0).
// Tipo 7 (kMsgTabletOrder, copiloto → host, 2 B): «guardar o sacar la tablet» (tipo y generación).
// Es un conmutador, no un ActionEvent: el host decide la acción y el paso (game::tablet_toggle y
// ActionDriver::submit), y lo que se graba es el ActionEvent resultante.
// Tipo 8 (kMsgTabletState, host → copiloto, 20 B): lo que el copiloto muestra de la tablet.
// Little-endian, campo a campo, con Out/In de net/wire.h. Sin ENet.
//
// Qué lleva el estado: la tablet guardada o fuera, la acción activa del copiloto con su fase y sus
// pasos de inicio y fin (pasos desde el último build() del host, el mismo origen que
// CarState::step y que ActionMachine::now(); sin mundo enviado, o sea a ciegas, cuentan desde el
// build() del host y no viajan estados del coche), y el resultado de la última orden con un
// contador: un suceso más corto que un fotograma (pedir y cancelar) viaja como contador.

#include "game/actions.h"
#include "net/protocol.h"

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>

namespace rally::net {

inline constexpr std::size_t kTabletOrderBytes = 2;
inline constexpr std::size_t kTabletStateBytes = 20;

struct TabletState {
    std::uint8_t generation = 0; // la pone Host::publish_tablet
    // Órdenes aplicadas desde que existe el Host: no se reinicia con el mundo (a ciegas la
    // generación no sube y el contador no puede bajar). Quien publica no lo reinicia en start().
    std::uint32_t orders = 0;
    game::EventKind last_kind = game::EventKind::Request; // 0 sin órdenes
    game::Reject last_result = game::Reject::Ok;          // 0 sin órdenes
    bool stowed = false;                                  // la tablet está guardada
    bool active = false;                                  // el copiloto tiene una acción activa
    std::uint8_t action = 0;                              // índice en la tabla (activa)
    game::Phase phase = game::Phase::Waiting;             // de su rama (activa)
    std::uint32_t start = 0;                              // paso de inicio (activa)
    std::uint32_t end = 0;                                // primer paso en que ya no está (activa)
    friend bool operator==(const TabletState&, const TabletState&) = default;

    // Rellena la parte de fondo con lo que expone la plataforma: now(), tablet_stowed() y
    // copilot_progress(). inicio = now - elapsed, fin = inicio + total (RALLY_CHECK: no negativos
    // y caben en u32). No toca el contador ni la generación.
    void observe(bool tablet_stowed, const game::ActionProgress& copilot, std::int64_t now);
    // Anota una orden aplicada (la sube en 1). Una orden que no pudo ni pedirse (función sin
    // evento, o sin máquina) la registra quien llama como (Request, Reject::UnknownAction).
    void record(game::EventKind kind, game::Reject result);
};

// Mensaje de una orden (2 B).
std::string encode_tablet_order(std::uint8_t generation);
// false si el tamaño o el tipo no cuadran. No lee fuera del mensaje.
bool decode_tablet_order(std::span<const std::uint8_t> in, std::uint8_t& generation);

// 20 B. false si un campo está fuera de rango o no es canónico (sin acción activa, acción, fase,
// inicio y fin valen 0; sin órdenes, tipo y resultado valen 0; con acción, fin >= inicio y la fase
// es cualquiera de Phase, también Done: la rama del copiloto puede acabar antes que la acción).
std::string encode_tablet_state(const TabletState& state);
bool decode_tablet_state(std::span<const std::uint8_t> in, TabletState& out);

} // namespace rally::net
