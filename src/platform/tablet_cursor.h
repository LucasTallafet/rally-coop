#pragma once

#include "game/direction_changes.h"
#include "net/notes_wire.h"

#include <vector>

namespace rally::platform {

// El cursor de la tablet (docs/01 §5.2, sin notas todavía): una `s` sobre el eje del tramo. Sin
// raylib ni SDL; solo lee `s` del coche (la del host) y los cambios de dirección.
//
// Por defecto está en el siguiente cambio de dirección por delante del coche y salta al siguiente
// cuando el coche lo pasa. Arriba salta al cambio siguiente desde el cursor y abajo al anterior
// (nunca por detrás del coche); mantenido más de kCursorHoldS desliza por la carretera, de
// kCursorSlideMin a kCursorSlideMax m/s en kCursorRampS. Un clic coloca el cursor. Si el coche
// pasa un cursor puesto a mano, vuelve al valor por defecto.

inline constexpr double kCursorHoldS = 0.3;      // s mantenido antes de deslizar
inline constexpr double kCursorSlideMin = 20.0;  // m/s al empezar a deslizar
inline constexpr double kCursorSlideMax = 200.0; // m/s tras kCursorRampS
inline constexpr double kCursorRampS = 2.0;      // s de la rampa (desde que empieza a deslizar)

// Con notas (lote 7, docs/01 §5.2): el valor por defecto es el siguiente cambio de dirección por
// delante del coche que no tiene nota (lo dice el host: net::NotesState). Un cambio «tiene nota» si
// hay un ancla en [s_start − kNoteSlackBefore, s_end]. Al enviar una nota de curva o un peligro
// (note_sent) el cursor salta al siguiente cambio sin nota por delante de lo enviado, sin esperar
// al estado que vuelve del host; ese salto se olvida cuando llega un estado con otra revisión.
// Con todos los cambios por delante con nota, se queda en el último. Sin estado de notas
// (nullptr) se comporta como en el lote 6.
inline constexpr double kNoteSlackBefore = 20.0; // m antes de s_start que aún cuentan como suya

// «La nota del cursor» (lote 10, corregir-tablet): el índice en `notes` de la última nota llegada
// con el ancla en [s_start − kNoteSlackBefore, s_end] del cambio de dirección del cursor, o −1. El
// cambio del cursor es el que lo contiene en [s_start, s_end]; si no, el que lo tiene en sus
// kNoteSlackBefore m previos (gana el primero si se solapan). Las notas que el coche ya pasó
// (ancla < car_s) no cuentan: el host las rechazaría («ya pasada»). El ancla que se manda es
// `notes.anchors[i]` tal como llega, nunca la `s` del cursor.
int cursor_note_index(const std::vector<game::DirectionChange>& changes, double cursor_s,
                      double car_s, const net::NotesState& notes);

// La dirección mantenida en un fotograma: +1 arriba (hacia delante), −1 abajo, 0 nada.
class TabletCursor {
public:
    // Una vez por fotograma. `s_car`: la del host; `length`: longitud del eje (tope del cursor);
    // `held`: la dirección mantenida (+1, −1 o 0); `dt`: segundos del fotograma.
    void update(const std::vector<game::DirectionChange>& changes, double s_car, double length,
                int held, double dt, const net::NotesState* notes = nullptr);
    // Se ha enviado una nota de curva o un peligro con ancla `s`: vuelve al valor por defecto,
    // saltando lo ya cantado. `notes_revision`: la del estado de notas en este momento.
    void note_sent(double s, std::uint32_t notes_revision);
    // Coloca el cursor a mano (el clic del puntero). Acotado a [s_car, length].
    void place(double s, double s_car, double length);
    // Inicio o L3: vuelve al valor por defecto (el siguiente cambio de dirección sin nota por
    // delante del coche). Quita solo lo puesto a mano: no toca lo ya cantado (skip_) ni la
    // dirección mantenida (si no, una flecha mantenida contaría como pulsación nueva y saltaría);
    // con una flecha mantenida, el deslizamiento vuelve a empezar a los kCursorHoldS. reset() no
    // sirve: borra también skip_.
    void use_default() {
        manual_ = false;
        hold_s_ = 0.0;
    }
    // Mundo nuevo.
    void reset() { *this = TabletCursor(); }

    // Hay cursor: sin cambios de dirección por delante y sin haberlo puesto, no hay.
    bool valid() const { return valid_; }
    double s() const { return s_; }
    // Puesto a mano (salto, deslizamiento o clic) y todavía por delante del coche.
    bool manual() const { return manual_; }

    // Velocidad de deslizamiento (m/s) tras `slid_s` segundos deslizando.
    static double slide_speed(double slid_s);

private:
    // El valor por defecto de este fotograma: false si no hay cambios por delante.
    bool default_s(const std::vector<game::DirectionChange>& changes, double s_car,
                   double& out) const;
    void jump(const std::vector<game::DirectionChange>& changes, double s_car, int dir);

    bool valid_ = false;
    bool manual_ = false;
    double s_ = 0.0;
    int held_ = 0;
    double hold_s_ = 0.0;
    const net::NotesState* notes_ = nullptr;
    bool skip_ = false; // saltar lo cantado hasta que llegue el estado de notas
    double skip_s_ = 0.0;
    std::uint32_t skip_revision_ = 0;
};

} // namespace rally::platform
