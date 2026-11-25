#pragma once

// Copiloto: la segunda instancia. Se conecta al host (127.0.0.1), recibe el mundo y los
// estados del coche, y los deja en un StateBuffer para interpolar. Sin reloj: el tiempo llega
// en service(now_s). Sin enet.h en este encabezado.

#include "game/notes.h"
#include "net/notes_wire.h"
#include "net/protocol.h"
#include "net/state_buffer.h"
#include "net/tablet_wire.h"

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>

namespace rally::net {

class Copilot {
public:
    Copilot();
    ~Copilot();
    Copilot(const Copilot&) = delete;
    Copilot& operator=(const Copilot&) = delete;

    // `address`: una IP (127.0.0.1). El copiloto se ata a 127.0.0.1, puerto libre.
    bool connect(std::string_view address, std::uint16_t port, std::string& error);

    // Recibe y, sin conexión, reintenta cada 1 s.
    void service(double now_s);

    // Mundo nuevo para construir (una vez cada uno).
    std::optional<WorldInfo> take_world();

    const StateBuffer& buffer() const;

    // Manda una orden de notas por el canal fiable. false, sin mandar nada, si no hay conexión
    // aceptada, si aún no ha llegado el mundo o si la orden no es válida (game::valid).
    bool send_note_order(const game::NoteOrder& order);
    // Lo que dice el host de las notas (anclas, última, revisión). Vacío tras cada mundo nuevo y
    // al desconectarse. No hay otra cuenta: el copiloto muestra lo que dice el host.
    const NotesState& notes() const;

    // Manda «guardar o sacar la tablet» por el canal fiable (otra pulsación durante la acción la
    // cancela: lo decide el host). Mismas guardas que send_note_order.
    bool send_tablet_order();
    // Lo que dice el host de la tablet. Vacío tras cada mundo nuevo y al desconectarse. El primer
    // estado de cada mundo o conexión es la base: solo cuentan las diferencias entre estados de
    // la misma generación (el contador `orders` no se reinicia y puede llegar con N > 0).
    const TabletState& tablet() const;

    // Red simulada (PCG32 sembrado): solo afecta a los estados recibidos.
    void set_impairment(const Impairment& impairment, std::uint64_t seed);

    LinkStats stats() const;
    // «conectado», «sin conexión, reintentando» o el motivo del rechazo del host.
    std::string_view status() const;

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace rally::net
