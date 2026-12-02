#pragma once

#include "game/copilot_bot.h"
#include "game/direction_changes.h"
#include "game/notes.h"
#include "io/notes_log.h"
#include "net/host.h"
#include "platform/fixed_step_clock.h"
#include "sim/stage_axis.h"

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace rally::platform {

// El lado host de las notas del copiloto (lote 7): la cola de notas de la partida y su registro.
// Sin raylib ni SDL; todo ocurre fuera del paso de simulación y solo lee la `s` del coche. La cola
// empieza vacía con cada mundo; el registro (un archivo por pasada, junto a las grabaciones) se
// abre al llegar la primera orden, para no dejar archivos vacíos.
//
// El copiloto bot (lote 8, docs/02 §10): `bot_step` lo llama una vez por paso de la simulación,
// siempre (aunque esté apagado o haya un copiloto: el índice de su plan solo avanza al emitir, y
// así al encenderlo a media pasada no canta lo que ya pasó). Lo que cambia es su salida: llega a
// la cola solo si está encendido y no hay un copiloto conectado. Sus órdenes pasan por un buzón de
// tamaño fijo con su paso y su `s`, y `flush_bot` (una vez por fotograma) las aplica y registra
// en el mismo registro que las de las personas: un solo archivo por pasada, y cada fila lleva en
// `origin` quién la mandó (`copiloto` o `bot`). El paso del registro no decrece: las órdenes
// cantadas del bot llevan el paso de su buzón; las de la persona y los vaciados del bot, el del
// fotograma, y en `pump` el buzón se aplica antes que las de la persona.
// Una orden registrada del bot, solo para los tests.
struct BotApplied {
    std::uint64_t step = 0;
    double s = 0.0;
    game::NoteOrder order;
};

class NotesSession {
public:
    NotesSession() = default;
    NotesSession(const NotesSession&) = delete;
    NotesSession& operator=(const NotesSession&) = delete;

    // Mundo nuevo con tramo: cola vacía; cierra el registro anterior. `log_path`: dónde irá el
    // registro (UTF-8); `stage_name`, a su cabecera.
    void start_stage(double stage_length, std::vector<game::DirectionChange> changes,
                     std::string stage_name, std::string log_path);
    // Mundo sin tramo (zona o recinto): no hay notas; las órdenes que lleguen se descartan.
    void start_without_stage();

    // Construye el bot del tramo (reserva memoria: al cargar, tras start_stage). Usa las curvas
    // de start_stage y el perfil de velocidad de referencia del eje.
    void attach_bot(const sim::StageAxis& axis);
    // Una vez por paso de la simulación, con el paso, la `s` y la velocidad (m/s) de ese paso.
    // Sin reservas.
    void bot_step(std::uint64_t step, double car_s, double speed);
    // Enciende o apaga la salida del bot. El cambio se resuelve en el siguiente flush_bot o pump.
    void set_bot_enabled(bool enabled) { bot_enabled_ = enabled; }
    bool bot_enabled() const { return bot_enabled_; }
    bool bot_present() const { return bot_.has_value(); }
    // Encendido, con bot y sin copiloto conectado: sus órdenes llegan a la cola.
    bool bot_active() const { return bot_enabled_ && bot_.has_value() && !copilot_present_; }
    bool copilot_present() const { return copilot_present_; }
    // Aplica lo que el bot dejó en el buzón y resuelve los cambios de estado (encendido, copiloto
    // que se va). Sin host lo llama el juego cada fotograma; con host, pump. Devuelve cuántas
    // órdenes aplicó (el vaciado cuenta).
    int flush_bot(std::uint64_t step, double car_s);
    // Para los tests: copia cada orden aplicada del bot (con su paso y su `s`) en `trace`.
    void set_bot_trace(std::vector<BotApplied>* trace) { trace_ = trace; }
    // Cuántas notas ha empezado a cantar el bot, según el espejo (igual que CopilotBot::started()).
    std::size_t bot_started() const { return mirror_item_ + (mirror_order_ > 0 ? 1 : 0); }
    // Aplica una orden como si la mandara una persona (la cola y el registro, con origen
    // `copiloto`).
    void apply_person_order(const game::NoteOrder& order, std::uint64_t step, double car_s);

    // Una vez por fotograma, tras `host.service()`: aplica lo que el bot dejó en el buzón, aplica
    // las órdenes recibidas, las registra, resuelve el bot (ver flush_bot) y publica el estado de
    // las notas. `step`: pasos de la
    // simulación; `car_s`: `s` del coche (la de SimWorld::stage_run()). Devuelve cuántas órdenes se
    // aplicaron en este fotograma.
    int pump(net::Host& host, std::uint64_t step, double car_s);

    const game::NoteQueue& queue() const { return queue_; }
    bool log_open() const { return log_.is_open(); }
    int log_rows() const { return log_.rows(); }
    // Último error del registro (vacío si ninguno); se dice en pantalla una vez.
    std::string take_error();
    // Cierra el registro (al salir).
    void close();

private:
    struct Pending {
        game::NoteOrder order;
        std::uint64_t step = 0;
        double s = 0.0;
    };
    // Como mucho una orden por fotograma (kBotOrderGapSteps > pasos por fotograma).
    static_assert(kMaxStepsPerFrame < static_cast<int>(game::kBotOrderGapSteps));
    static constexpr std::size_t kMailboxSize = 2;

    void open_log();
    void apply_bot_order(const game::NoteOrder& order, std::uint64_t step, double car_s);
    void clear_for_bot(std::uint64_t step, double car_s);
    void resolve_bot_state(bool copilot_now, std::uint64_t step, double car_s, bool before_orders);
    int deliver_mailbox();
    game::NoteQueue queue_;
    io::NotesLog log_;
    std::optional<game::CopilotBot> bot_;
    // Espejo de la cuenta privada del bot: cuántas órdenes de la nota en curso ha mandado.
    std::size_t mirror_item_ = 0;
    int mirror_order_ = 0;
    bool bot_enabled_ = false;
    bool copilot_present_ = false;
    bool bot_was_active_ = false;
    bool discarding_ = false; // tira lo que queda de una nota a medias
    std::array<Pending, kMailboxSize> mailbox_{};
    std::size_t mailbox_count_ = 0;
    std::vector<BotApplied>* trace_ = nullptr;
    std::vector<game::DirectionChange> changes_;
    std::string stage_name_;
    std::string log_path_;
    std::string error_;
    bool stage_ = false;
};

} // namespace rally::platform
