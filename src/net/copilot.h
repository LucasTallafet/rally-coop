#pragma once

// Copiloto: la segunda instancia. Se conecta al host (IP o nombre), recibe el mundo y los
// estados del coche, y los deja en un StateBuffer para interpolar. Sin reloj: el tiempo llega
// en service(now_s). Sin enet.h en este encabezado.

#include "game/notes.h"
#include "net/address.h"
#include "net/buffer_policy.h"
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

// Lo que la pantalla y el registro muestran del búfer de interpolación (se actualiza en service).
struct BufferInfo {
    double delay_s = kBufferLocal; // en uso
    int delay_steps = 24;          // el mismo, en pasos de simulación
    double target_s = kBufferLocal;
    BufferMode mode = BufferMode::Local;
    LinkQuality quality;      // ventana de 5 s; la pérdida y σ son del copiloto (no viajan al host)
    bool server_local = true; // el host está en bucle local
};

class Copilot {
public:
    Copilot();
    ~Copilot();
    Copilot(const Copilot&) = delete;
    Copilot& operator=(const Copilot&) = delete;

    // `address`: una IPv4 numérica, `localhost` o un nombre (se resuelve una sola vez, aquí, con la
    // llamada del sistema, bloqueante, solo IPv4; los reintentos usan la IPv4 guardada). Si el
    // host es de bucle local, el copiloto se ata a 127.0.0.1 (sin aviso del cortafuegos); si no, a
    // cualquier interfaz. Puerto libre.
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

    // Red simulada (PCG32 sembrado): solo afecta a los estados recibidos. «Sin red simulada» es
    // un Impairment con todo a cero.
    void set_impairment(const Impairment& impairment, std::uint64_t seed);

    // Valor fijo del búfer de interpolación (s, acotado a 60-150 ms), o nada para el automático.
    // Cualquier cambio del búfer, también este, pasa por el limitador de 5 ms/s.
    void set_fixed_buffer(std::optional<double> delay_s);
    const BufferInfo& buffer_info() const;
    // El host (la dirección resuelta) está en 127.0.0.0/8.
    bool server_local() const;

    LinkStats stats() const;
    // «conectado», «sin conexión, reintentando» o el motivo del rechazo del host.
    std::string_view status() const;

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace rally::net
