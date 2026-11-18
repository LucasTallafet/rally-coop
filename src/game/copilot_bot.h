#pragma once

#include "game/direction_changes.h"
#include "game/notes.h"
#include "sim/reference_speed.h"
#include "sim/stage_axis.h"

#include <array>
#include <cstdint>
#include <vector>

namespace rally::game {

// Copiloto bot de desarrollo (lote 8, docs/02 §10): canta las notas de un tramo a partir de su
// geometría y de la velocidad de referencia, para probar el panel, los pitidos y el ritmo
// conduciendo solo. Puro: sin red, sin plataforma, sin reloj ni aleatorios. Es estado del juego:
// no entra en el SaveState, en state_hash() ni en el .rrec. El host aplica sus órdenes a la
// NoteQueue por el mismo camino que las de un copiloto; con un copiloto conectado, el host no
// llama a update().
//
// Qué canta: el grado (de la velocidad límite local de la curva, sim::reference_grade), el lado,
// «se cierra» / «se abre» si el radio mínimo cambia mucho entre las dos mitades, «cresta» si el
// alzado tapa la curva o limita la velocidad de referencia, «salto» donde la referencia lo marca,
// y la distancia a la curva siguiente (de 10 en 10, 0 = «y»). Los peligros que no salen de la
// geometría (piedras, baches, se estrecha, contraperalte, no cortes, cuidado) y «larga» no los
// canta.

// Una orden como mucho cada 0,4 s (96 pasos a 240 Hz): el gesto de un dial de una persona. Siempre
// como diferencia entre pasos (el número de paso no vuelve a 0 al reconstruir el mundo).
inline constexpr std::uint64_t kBotOrderGapSteps = 96;
// Cuánto antes del ancla canta: 5 s a la velocidad actual, y nunca a menos de 60 m.
inline constexpr double kBotLeadSeconds = 5.0;
inline constexpr double kBotLeadMinMetres = 60.0;
// Un peligro entra en la nota de un cambio si su zona toca [s_start − 20 m, s_end]. Es
// kNoteSlackBefore de platform/tablet_cursor.h (la tolerancia con la que la tablet decide que una
// nota es de un cambio); se repite aquí porque juego no incluye plataforma.
inline constexpr double kBotSlackBefore = 20.0;
// Distancia menor que esto: 0 («y»: enlaza con la siguiente curva).
inline constexpr double kBotLinkBelowMetres = 20.0;
// «Se cierra» / «se abre»: cociente del radio mínimo de una mitad entre el de la otra.
inline constexpr double kBotChangeRatio = 1.7;
// Premisas de «cresta» por visibilidad (tapa si lo hace desde todas las distancias): ojo a 1,05 m
// (el .car, hallazgo 2.4), punto mirado a 0,5 m sobre el eje en el ancla, mirando desde 60 a 100 m
// antes (el bot canta a 60 m o más), con la `s` como eje horizontal (sin la planta), alzado cada 2
// m.
inline constexpr double kBotEyeHeight = 1.05;
inline constexpr double kBotTargetHeight = 0.5;
inline constexpr double kBotViewFrom = 60.0;
inline constexpr double kBotViewTo = 100.0;
inline constexpr double kBotViewStep = 10.0;
inline constexpr double kBotProfileStep = 2.0;

// Distancia que canta el bot para una real de `metres`: 0 («y») si es menor que 20 m, si no
// redondeada a 10 m (el medio hacia arriba) y luego acotada a 990. Con tolerancia de 1e-6 en los
// límites. rmath no tiene round y la cola rechaza lo que no sea múltiplo de 10.
int bot_distance_metres(double metres);

inline constexpr int kBotMaxOrders = 6; // curva, modificadores, peligros y distancia

// Una nota del plan: sus órdenes en el orden en que se mandan.
struct BotItem {
    double anchor_s = 0.0;
    bool corner = true;           // false: peligro solo
    int change = -1;              // índice del cambio de dirección (curvas)
    double raw_distance_m = -1.0; // antes de redondear; < 0 si no lleva
    std::array<NoteOrder, kBotMaxOrders> orders{};
    int count = 0;
};

class CopilotBot {
public:
    // Calcula el plan entero (reserva memoria: al cargar). No guarda referencias a los
    // argumentos. `changes` son los de direction_changes(axis).
    CopilotBot(const sim::StageAxis& axis, const std::vector<DirectionChange>& changes,
               const sim::ReferenceSpeedProfile& profile);

    // Mundo nuevo (igual que construir otro bot): el plan se conserva y se canta otra vez.
    void reset();

    // Una vez por paso o por fotograma. `step`: número de paso (solo cuentan las diferencias);
    // `car_s`: la `s` del coche; `speed`: su velocidad en m/s (NaN o negativa cuenta como 0).
    // Devuelve true y rellena `out` con la orden que toca, como mucho una por llamada y una cada
    // kBotOrderGapSteps. Sin reservas. El índice solo avanza al emitir: una nota cuya ancla ya
    // queda atrás se canta igual (tras un atajo, o si el coche se recoloca, la cola decide).
    bool update(std::uint64_t step, double car_s, double speed, NoteOrder& out);

    // Para el informe: el menor margen (m) con que la cresta tapa (+) o deja ver (−) la curva que
    // empieza en `anchor` (ver crest_hides en copilot_bot.cpp).
    static bool crest_hides_curve(const sim::StageAxis& axis, double anchor, double& margin);

    const std::vector<BotItem>& plan() const { return plan_; }
    // Cuántas notas se han empezado a cantar.
    std::size_t started() const { return item_ + (order_ > 0 ? 1 : 0); }

private:
    std::vector<BotItem> plan_;
    double length_ = 0.0;
    std::size_t item_ = 0; // nota en curso
    int order_ = 0;        // órdenes ya mandadas de esa nota
    bool has_last_ = false;
    std::uint64_t last_step_ = 0;
};

} // namespace rally::game
