#pragma once

#include "game/notes.h"
#include "platform/copilot_wheel.h"

#include <array>
#include <cstdint>
#include <string>

namespace rally::platform {

// Los diales del copiloto (docs/01 §5.3, lotes 7 y 8): dial principal (nota de curva), secundario
// (los tres modificadores), peligros (los ocho), distancia (solo el contador de metros) y borrar.
// Sin raylib ni SDL: las tres entradas (mando, ratón y teclado; platform/copilot_dial_input) se
// reducen a un DialsInput por fotograma y aquí vive la única lógica.
//
// Un dial se abre al mantener su control, se elige la posición y se confirma al soltar; con el
// vector en el centro (o sin número, con el teclado) soltar cancela. Mientras hay un dial abierto,
// los demás no se abren. El juego nunca rellena la distancia: la que sale es la que eligió el
// copiloto, y DistanceCounter no recibe ni la `s` del coche ni los cambios de dirección.

enum class DialKind : std::uint8_t { None, Main, Secondary, Hazard, Distance };

// Contador de metros (de 0 a 990, de 10 en 10, parte de 50; 0 se ve y se canta como «y»).
// Mantenido, repite: la primera pulsación cuenta al instante, tras kCounterFirstRepeatS repite
// kCounterSlowRate veces por segundo y, pasado kCounterFastAfterS, kCounterFastRate. No lee nada
// del coche ni del tramo.
inline constexpr int kCounterStartM = 50;
inline constexpr int kCounterStepM = 10;
inline constexpr int kCounterMaxM = 990;
inline constexpr double kCounterFirstRepeatS = 0.4;
inline constexpr double kCounterSlowRate = 8.0;   // pasos por segundo
inline constexpr double kCounterFastAfterS = 1.5; // s mantenido tras empezar a repetir
inline constexpr double kCounterFastRate = 20.0;

// Lo que enseña el contador: «y» con 0 m, si no «N m».
std::string distance_label(int metres);

class DistanceCounter {
public:
    // Una vez por fotograma: `held` = −1 ([−]), +1 ([+]) o 0.
    void update(int held, double dt_s);
    int metres() const { return metres_; }
    // [cantar]: los metros elegidos; el contador vuelve a 50.
    int sing();
    void reset() { *this = DistanceCounter(); }
    // Para el test de «mantenido repite» y el dibujo.
    bool changed() const { return changed_; }

private:
    int metres_ = kCounterStartM;
    int held_ = 0;
    double hold_s_ = 0.0;   // desde que se pulsó
    double repeat_s_ = 0.0; // acumulado hacia el próximo paso
    bool changed_ = false;
};

// Borrar (una pulsación borra la nota del cursor o, sin ella, la última; mantenido kEraseHoldS
// vacía todas las notas). Nunca las dos.
inline constexpr double kEraseHoldS = 1.0;
enum class EraseEvent : std::uint8_t { None, EraseLast, ClearAll };
// Texto del botón de borrar: «borrar» mientras se mantiene y se llena (una pulsación corta borra
// una sola nota); «vaciado» solo cuando la orden de vaciar ya salió. Escribir «vaciando...» desde
// la primera pulsación hacía soltar a quien mantenía y a quien solo borraba una nota (lote 11).
inline const char* erase_button_label(bool cleared) { return cleared ? "vaciado" : "borrar"; }

class EraseButton {
public:
    EraseEvent update(bool down, double dt_s);
    // 0..1 hacia el vaciado, para dibujar el progreso.
    // Ya salió la orden de vaciar y el botón sigue pulsado.
    bool cleared() const { return down_ && fired_; }
    double progress() const {
        return down_ ? (held_s_ < kEraseHoldS ? held_s_ / kEraseHoldS : 1.0) : 0.0;
    }

private:
    bool down_ = false;
    bool fired_ = false;
    double held_s_ = 0.0;
};

// Lo que dan las tres entradas en un fotograma.
struct DialsInput {
    // Controles que abren un dial (mantenidos).
    bool main_left = false; // hombro izquierdo / flecha izquierda / media rueda izquierda
    bool main_right = false;
    bool secondary = false;
    bool hazard = false;
    bool distance = false;
    // Elección analógica (stick o puntero relativo a la rueda): x a la derecha, y arriba.
    bool analog = false;
    float x = 0.0f;
    float y = 0.0f;
    // Elección directa de esta pulsación (teclado), −1 ninguna.
    int direct = -1;
    // Contador: [−] / [+] mantenido y [cantar] pulsado.
    int step_held = 0;
    bool sing_pressed = false;
    // Borrar, mantenido.
    bool erase_down = false;
};

// Posiciones del dial principal: 0 = «6» … 5 = «1», 6 = H. Teclado: 1–6 y H.
inline constexpr int kMainHairpinIndex = 6;
game::NoteGrade main_dial_grade(int index);
// Posiciones del secundario (docs/01 §5.3): se cierra, se abre y larga.
inline constexpr int kSecondaryCount = 3;
game::NoteMark secondary_mark(int index); // index 0..2
// Posiciones del dial de peligros (docs/01 §5.3), en sentido horario desde arriba: cresta, salto,
// cuidado, no cortes, baches, piedras, se estrecha y contraperalte.
inline constexpr int kHazardCount = 8;
game::NoteMark hazard_mark(int index); // index 0..7

constexpr int kMaxDialOrders = 4;
struct DialsOutput {
    std::array<game::NoteOrder, kMaxDialOrders> orders;
    int count = 0;
    // Una nota de curva o un peligro habría salido, pero no hay ancla (el cursor no está en ningún
    // sitio): se dice en pantalla.
    bool no_anchor = false;
    void add(const game::NoteOrder& order) {
        if (count < kMaxDialOrders) {
            orders[static_cast<std::size_t>(count++)] = order;
        }
    }
};

// Respuesta al confirmar (lote 9, ajustes-plataforma; Lucas: «echo en falta que, al pulsar los
// botones, pueda ver una respuesta en pantalla»): la posición elegida del dial da un destello corto
// y se apaga sola. Es el mismo con el mando, el teclado y el ratón (los tres llegan a update()).
inline constexpr double kConfirmFlashS = 0.15; // s: de partida, se ajusta jugando

// La fila de la última nota («última: …») se marca cuando entra una nota nueva en la cola del host
// (lo que el host aplicó, no lo que se envió: la tablet no cuenta con la red). Solo mira la
// revisión de la cola y cuántas notas hay: una nota nueva o un modificador la marcan; borrar, no.
class ArrivalFlash {
public:
    // Una vez por fotograma con lo que manda el host. La primera observación solo recuerda, y una
    // generación nueva (otro mundo: la cola vuelve a la revisión 0) también.
    void observe(std::uint8_t generation, std::uint32_t revision, bool applied_last, int count,
                 double now_s);
    // 1 al entrar la nota, 0 a los kConfirmFlashS (y antes de que entre ninguna).
    double fraction(double now_s) const;
    void reset() { *this = ArrivalFlash(); }

private:
    bool seen_ = false;
    std::uint8_t generation_ = 0;
    std::uint32_t revision_ = 0;
    int count_ = 0;
    double start_s_ = -1.0e9;
};

// Lo que dibuja la pantalla.
struct DialsView {
    DialKind open = DialKind::None;
    game::NoteSide side = game::NoteSide::None; // del principal
    int selected = -1;                          // posición elegida del dial abierto
    int counter_m = kCounterStartM;
    double erase_progress = 0.0;
    bool erase_cleared = false; // la orden de vaciar ya salió (botón aún pulsado)
    // El destello de lo que se acaba de confirmar: qué dial, la posición (−1 en la distancia, que
    // enseña todo el contador), el lado del principal y cuánto queda (1 → 0).
    DialKind flash = DialKind::None;
    game::NoteSide flash_side = game::NoteSide::None;
    int flash_selected = -1;
    double flash_fraction = 0.0;
};

// La nota del cursor (lote 10, corregir-tablet; tablet_cursor.h: cursor_note_index): su ancla
// exacta, tal como la manda el host. Con ella, cantar en el dial principal corrige esa nota y la
// pulsación corta de borrar la borra a ella; sin ella, cantar añade («curva») y borrar quita la
// última. Es un dato aparte de `anchor_s` (la `s` del cursor, donde se añade).
struct CursorNote {
    bool valid = false;
    double s = 0.0;
};

// Lo que dibuja el botón de borrar: el texto y si va resaltado (solo al vaciar). Función pura de la
// vista: el dibujo no decide nada por su cuenta, y un test fija las dos formas.
struct EraseButtonText {
    const char* text = "borrar";
    bool highlight = false;
};
inline EraseButtonText erase_button_text(const DialsView& view) {
    return {erase_button_label(view.erase_cleared), view.erase_cleared};
}

class CopilotDials {
public:
    // Una vez por fotograma. `anchor_s`/`anchor_valid`: dónde está el cursor (el ancla de la nota
    // de curva o del peligro solo); solo se mira al confirmar. `attach_to_last`: hay una última
    // nota y el copiloto no ha movido el cursor a mano desde que la envió: un peligro del dial
    // de peligros va entonces a esa nota (mark_order); si no, solo en el cursor (hazard_order). Los
    // modificadores van siempre a la última nota.
    DialsOutput update(const DialsInput& in, double dt_s, double anchor_s, bool anchor_valid,
                       bool attach_to_last, const CursorNote& cursor_note = {});
    // Cierra el dial abierto sin cantar nada (la ayuda se abre, el mundo cambia).
    void cancel();

    DialsView view() const;
    bool open() const { return open_ != DialKind::None; }
    void reset() { *this = CopilotDials(); }

private:
    void confirm(DialsOutput& out, double anchor_s, bool anchor_valid, bool attach_to_last,
                 const CursorNote& cursor_note);

    void start_flash(DialKind kind, game::NoteSide side, int selected);

    DialKind open_ = DialKind::None;
    game::NoteSide side_ = game::NoteSide::None;
    int selected_ = -1;
    DialKind flash_kind_ = DialKind::None;
    game::NoteSide flash_side_ = game::NoteSide::None;
    int flash_selected_ = -1;
    double flash_left_s_ = 0.0;
    bool counter_stepped_ = false;
    DistanceCounter counter_;
    EraseButton erase_;
};

} // namespace rally::platform
