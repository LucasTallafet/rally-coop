#pragma once

// Host: el juego que conduce. Escucha en 127.0.0.1 (o en todas las interfaces si se pide), acepta
// un solo copiloto y le manda el mundo (canal fiable) y el estado del coche a 30 Hz (canal no
// fiable, protocolo 2). No lee la simulación salvo en after_steps, y solo la lee. Sin enet.h en
// este encabezado.

#include "game/notes.h"
#include "net/address.h"
#include "net/protocol.h"
#include "net/tablet_wire.h"
#include "sim/sim_world.h"

#include <cstdint>
#include <memory>
#include <string>

namespace rally::net {

class Host {
public:
    Host();
    ~Host();
    Host(const Host&) = delete;
    Host& operator=(const Host&) = delete;

    // Escucha en 127.0.0.1 (sin aviso del cortafuegos en una sesión en un PC) y, con `open`, en
    // todas las interfaces (jugar desde otra casa). port 0 = uno libre (tests; port() dice cuál).
    bool start(std::uint16_t port, std::string& error, bool open = false);
    std::uint16_t port() const;
    Ipv4 listen_address() const;

    // Mundo nuevo (cada build()): la generación sube en 1 (u8, con vuelta de 255 a 0) y se manda
    // al copiloto conectado; si se conecta después, se manda al aceptarlo.
    // `stage_ground_hash`: SimWorld::stage_ground_hash() (0 sin tramo; protocolo 2).
    void set_world(std::string world_bytes, std::string car_text, std::uint64_t zone_hash,
                   std::uint64_t stage_ground_hash = 0);

    // Tras los pasos de un fotograma; `step` = pasos desde el último build(). Manda un estado si
    // el paso cruza un múltiplo de 8 (el primero tras set_world, siempre). `reset_since_last`:
    // el coche se recolocó desde la última llamada; suma 1 al contador que viaja en todos los
    // estados (módulo 256), se envíe o no un estado en este paso; un atajo del tramo
    // (StageRunState::shortcuts) lo suma también, sin que el llamador lo diga. Solo lee `world`,
    // que tiene que tener la telemetría encendida (el juego la enciende en cada reset()); sin
    // copiloto aceptado no lee nada.
    void after_steps(const sim::SimWorld& world, std::uint32_t step, bool reset_since_last);

    // Una vez por fotograma: acepta, responde y recibe.
    void service();

    // Órdenes de notas del copiloto aceptado (canal fiable), en el orden en que llegaron. false si
    // no hay. Solo las del mundo actual: la generación sube en cada envío del mundo (también al
    // reconectar), y una orden en vuelo de la anterior se descarta y se cuenta
    // (LinkStats::orders_dropped). El buzón está reservado a kMaxNotes y nunca descarta por
    // tamaño; quien lo vacía es quien aplica las órdenes a su NoteQueue.
    bool take_note_order(game::NoteOrder& out);

    // Manda al copiloto el estado de las notas (cola, última, pendientes) si cambió la revisión,
    // si es un mundo o un copiloto nuevo. Una vez por fotograma, tras aplicar las órdenes. Sin
    // copiloto no hace nada.
    void publish_notes(const game::NoteQueue& queue);

    // Órdenes «guardar o sacar la tablet» del copiloto aceptado (canal fiable): true una vez por
    // cada orden pendiente, en orden. Solo las del mundo actual; el resto se descarta y se cuenta
    // (LinkStats::tablet_orders_dropped). El buzón es un contador de tamaño fijo
    // (kMaxTabletOrders, sin reservas); lo que no cabe se descarta y se cuenta. Quien las saca las
    // pasa por game::tablet_toggle y ActionDriver::submit, una a una.
    static constexpr int kMaxTabletOrders = 8; // pulsaciones por fotograma, con margen
    bool take_tablet_order();

    // Manda al copiloto el estado de la tablet si cambió respecto a lo último publicado, o si es un
    // mundo o un copiloto nuevo. Sella la generación. Una vez por fotograma, tras aplicar las
    // órdenes. Sin copiloto no hace nada. `state.orders` no se reinicia con el mundo.
    void publish_tablet(const TabletState& state);

    bool copilot_connected() const;
    // El copiloto aceptado está en 127.0.0.0/8 (por la dirección de su par). Una dirección del
    // propio PC que no sea de bucle local (LAN, Tailscale) cuenta como remota. false sin copiloto.
    bool copilot_local() const;
    LinkStats stats() const;

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace rally::net
