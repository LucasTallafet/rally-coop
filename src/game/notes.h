#pragma once

#include "game/direction_changes.h"

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace rally::game {

// Notas del copiloto (docs/01 §5): el modelo, las órdenes y la cola del host. Puro: sin red ni
// plataforma, sin reloj; la única matemática es el redondeo del ancla a mm (`rmath`). Es estado del
// juego, no de la simulación: no entra en el SaveState (fase 5) ni en state_hash() ni en el .rrec.
//
// El juego nunca modifica una nota (docs/01 §5.4): ni corrige el grado, ni ajusta los metros, ni
// descarta, ni une. Lo único que hace con el ancla es acotarla al tramo. Que una nota esté pasada
// es una comparación con la `s` del coche (`s_nota < car_s`), no un campo: si el coche se recoloca
// por detrás de un ancla, la nota vuelve a estar por delante.

inline constexpr int kMaxNotes = 256; // capacidad fija de la cola
inline constexpr int kMaxNoteDistanceM = 990;

// None = peligro solo. 1..6 y H (Hairpin) como en docs/01 §5.1.
enum class NoteGrade : std::uint8_t { None = 0, G1, G2, G3, G4, G5, G6, Hairpin };
enum class NoteSide : std::uint8_t { None = 0, Left, Right };

// Lo que añade el dial secundario; el valor es el bit en Note::marks. Modificadores: Tightens
// (se cierra), Opens (se abre) y Long (larga). Los otros ocho son peligros (is_hazard), incluido
// «no cortes». Los números de 0 a 6 son los de siempre; los cuatro últimos son nuevos (lote 8).
enum class NoteMark : std::uint8_t {
    Tightens = 0,
    Opens,
    DontCut,
    Long,
    Crest,
    Jump,
    Caution,
    Bumps,
    Rocks,
    Narrows,
    AdverseCamber
};
inline constexpr int kNoteMarkCount = 11;
constexpr bool is_hazard(NoteMark mark) {
    return mark != NoteMark::Tightens && mark != NoteMark::Opens && mark != NoteMark::Long;
}
constexpr std::uint16_t mark_bit(NoteMark mark) {
    return static_cast<std::uint16_t>(1u << static_cast<unsigned>(mark));
}

// Qué lleva pegado después de la nota: nada o metros. Los metros van de 10 en 10 de 0 a 990 y
// 0 se lee «y» (enlaza con la siguiente).
enum class DistanceKind : std::uint8_t {
    None = 0,
    Metres = 1,
};
// La forma de elegirla. Hoy solo el contador; el byte se queda en la red y en el registro.
// Un valor mayor que Counter (el 2 era la rueda del lote 7) se rechaza.
enum class DistanceSource : std::uint8_t { None = 0, Counter = 1 };

struct NoteDistance {
    DistanceKind kind = DistanceKind::None;
    std::uint16_t metres = 0; // 0..990 de 10 en 10; 0 = «y»; solo con Metres, si no 0
    DistanceSource source = DistanceSource::None;
    friend bool operator==(const NoteDistance&, const NoteDistance&) = default;
};

// Contador: metros de 0 a 990. Acota al rango pero NO redondea a múltiplos de 10: el juego no
// elige por el copiloto (docs/01 §5.4); un valor que no sea múltiplo de 10 la cola lo rechaza.
NoteDistance counter_distance(int metres);

struct Note {
    std::uint32_t id = 0; // desde 1, creciente; vuelve a empezar con reset()
    double s = 0.0;       // ancla, m sobre el esqueleto
    NoteGrade grade = NoteGrade::None;
    NoteSide side = NoteSide::None;
    std::uint16_t marks = 0; // bits de NoteMark
    NoteDistance distance;
    friend bool operator==(const Note&, const Note&) = default;
};

enum class NoteOrderKind : std::uint8_t {
    Corner = 1,  // nota de curva: s, grade, side
    Hazard,      // peligro solo: s, mark (uno de los 8 peligros)
    Mark,        // modificador o peligro a la última nota: mark
    Distance,    // distancia a la última nota: distance
    EraseLast,   // borra la última
    ClearAll,    // vacía la cola entera, también las notas que el coche ya ha pasado
    CorrectNote, // corrige la nota con ese ancla (en mm): s, grade, side nuevos
    EraseThis,   // borra la nota con ese ancla (en mm): s
};

// Los campos que una orden no usa valen su valor por defecto.
struct NoteOrder {
    NoteOrderKind kind = NoteOrderKind::Corner;
    double s = 0.0;
    NoteGrade grade = NoteGrade::None;
    NoteSide side = NoteSide::None;
    NoteMark mark = NoteMark::Tightens;
    NoteDistance distance;
    friend bool operator==(const NoteOrder&, const NoteOrder&) = default;
};

NoteOrder corner_order(double s, NoteGrade grade, NoteSide side);
NoteOrder hazard_order(double s, NoteMark hazard);
NoteOrder mark_order(NoteMark mark);
NoteOrder distance_order(const NoteDistance& distance);
NoteOrder erase_last_order();
NoteOrder clear_all_order();
// `s` es el ancla de una nota tal como la da NotesState (mm). El host no busca la más cercana: la
// nota tiene que tener ese ancla en mm (anchor_mm), y si hay varias, es la que llegó la última.
NoteOrder correct_order(double s, NoteGrade grade, NoteSide side);
NoteOrder erase_this_order(double s);

// El ancla en milímetros enteros, con la fórmula de net::to_mm (rally_game no depende de
// rally_net; un test de tests/net comprueba que dan lo mismo). Dos anclas son «la misma» si
// coinciden en mm.
std::int32_t anchor_mm(double s);

// Rangos válidos. Una orden que no lo es, la cola la rechaza (Invalid) y la red no la manda ni
// la acepta. La forma de la distancia es None si y solo si la clase es None; los metros valen 0
// salvo con Metres, y entonces son múltiplo de 10 y no pasan de 990.
bool valid(const NoteDistance& distance);
bool valid(const NoteOrder& order);

enum class NoteResult : std::uint8_t {
    Applied = 0,
    NoNote,  // modificador, distancia, borrado o vaciado sin nota previa; corregir o borrar esta
             // sin una nota con ese ancla
    Invalid, // fuera de rango
    Passed,  // corregir, modificar o poner distancia a una nota que el coche ya ha pasado
             // (ancla < `car_s`)
};

// Lo que hizo una orden; también lo que necesita el registro.
struct NoteApplied {
    NoteResult result = NoteResult::Applied;
    bool has_note = false; // `note`: la añadida o cambiada; en EraseLast y EraseThis, la borrada
                           // tal como era; en CorrectNote, la nueva; en Mark y Distance
                           // rechazadas por Passed, la nota destino tal como está
    Note note;
    // Solo CorrectNote: la nota tal como era (aplicada, o rechazada por Passed).
    bool has_old = false;
    Note old_note;
    // Notas quitadas: EraseLast 0 o 1; ClearAll 0..kMaxNotes; con la cola llena, la orden que
    // añade una nota echa la que llegó primero y vale 1; EraseThis 0 o 1. CorrectNote vale 0: no
    // es un borrado.
    int erased = 0;
};

// Lo que dibuja el panel, función pura de la cola y de la `s` del coche.
struct NotesView {
    bool has_next = false;
    bool has_after = false;
    Note
        next; // la de ancla más cercana por delante (s >= car_s); a igual ancla, la que llegó antes
    Note after;    // la siguiente a esa
    int ahead = 0; // cuántas hay por delante, contando esas dos
};

class NoteQueue {
public:
    // Mundo nuevo: cola vacía, ids desde 1, revisión y borradas a 0. `stage_length`: longitud del
    // eje (tope del ancla).
    void reset(double stage_length);

    // Aplica una orden en el orden en que llega. Sin reservas. Con la cola llena (kMaxNotes), una
    // curva o un peligro echa la nota que llegó primero (por llegada, no por ancla). `car_s`: la
    // de SimWorld::stage_run() del host; CorrectNote, Mark y Distance la usan (Passed si la nota
    // destino tiene s < car_s).
    // Resultados, en este orden: Invalid, NoNote, Passed.
    // CorrectNote: la nota con ese ancla en mm (la última llegada) cambia de grado y de lado,
    // pierde marcas y distancia, conserva su `s`, pasa al final de la llegada con un id nuevo y no
    // cuenta como borrada. EraseThis: la quita, también si está pasada, y cuenta como borrada.
    NoteApplied apply(const NoteOrder& order, double car_s);

    // Sin reservas.
    NotesView view(double car_s) const;

    int size() const { return count_; }
    const Note& at(int index) const { return notes_[static_cast<std::size_t>(index)]; } // llegada
    bool has_last() const { return count_ > 0; }
    const Note& last() const { return notes_[static_cast<std::size_t>(count_ - 1)]; }

    // Sube en 1 en cada apply(), se aplique o no (la red manda el estado si cambia).
    std::uint32_t revision() const { return revision_; }
    NoteResult last_result() const { return last_result_; }

    // Borradas, para tacharlas una vez cada una: contador total y las últimas kMaxNotes. El panel
    // guarda el último total visto y lee de ahí hasta erased_total(). Vuelve a 0 con reset().
    std::uint32_t erased_total() const { return erased_total_; }
    const Note& erased(std::uint32_t index) const { return erased_[index % kMaxNotes]; }

private:
    void push_erased(const Note& note);

    std::array<Note, kMaxNotes> notes_{};
    std::array<Note, kMaxNotes> erased_{};
    int count_ = 0;
    double length_ = 0.0;
    std::uint32_t next_id_ = 1;
    std::uint32_t revision_ = 0;
    std::uint32_t erased_total_ = 0;
    NoteResult last_result_ = NoteResult::Applied;
};

// Textos en español, para el registro y los tests. Las marcas, en un orden fijo: se cierra, se
// abre, larga, cresta, salto, cuidado, no cortes, baches, piedras, se estrecha, contraperalte.
//   note_call_text: «3 izquierda se cierra», «H derecha», «cuidado», «6 derecha cresta».
//   distance_text: «», «y» (0 m), «80».
//   note_text: las dos, separadas por un espacio: «3 izquierda larga 80».
std::string note_call_text(const Note& note);
std::string distance_text(const NoteDistance& distance);
std::string note_text(const Note& note);

// Distancia real para el registro: del final del cambio de dirección más cercano al ancla al
// principio del siguiente. «Más cercano»: el de menor distancia del ancla a [s_start, s_end] (0 si
// cae dentro); a igual distancia, el de s_start mayor. false si no hay cambios o el más cercano es
// el último. No reserva.
bool real_distance_after(const std::vector<DirectionChange>& changes, double anchor_s,
                         double& metres);

} // namespace rally::game
