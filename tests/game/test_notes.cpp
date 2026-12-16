#include "game/direction_changes.h"
#include "game/notes.h"
#include "new_counter.h"
#include "sim/pcg32.h"
#include "sim/stage_axis.h"
#include "stage_driver.h"

#include <doctest/doctest.h>

#include <cmath>
#include <cstdint>
#include <limits>
#include <string>
#include <utility>
#include <vector>

using namespace rally::game;

namespace {

NoteOrder corner(double s, NoteGrade g, NoteSide side) { return corner_order(s, g, side); }

// Modelo de referencia, escrito aparte de NoteQueue: un vector y las reglas de docs/01 §5.3.
struct Model {
    std::vector<Note> notes;
    std::vector<std::uint32_t> erased_ids;
    std::uint32_t next_id = 1;
    double length = 0.0;

    // El ancla en mm, redondeada aparte de game::anchor_mm: el modelo no usa lo que prueba.
    static long long mm(double s) { return static_cast<long long>(std::floor(s * 1000.0 + 0.5)); }

    // Índice de la última nota llegada con ese ancla en mm, o -1.
    int find(double s) const {
        for (int i = static_cast<int>(notes.size()) - 1; i >= 0; --i) {
            if (mm(notes[static_cast<std::size_t>(i)].s) == mm(s)) {
                return i;
            }
        }
        return -1;
    }

    NoteResult apply(const NoteOrder& o, double car_s) {
        if (!valid(o)) {
            return NoteResult::Invalid;
        }
        switch (o.kind) {
        case NoteOrderKind::Corner:
        case NoteOrderKind::Hazard: {
            if (notes.size() >= static_cast<std::size_t>(kMaxNotes)) {
                erased_ids.push_back(notes.front().id); // se va la que llegó primero
                notes.erase(notes.begin());
            }
            Note n;
            n.id = next_id++;
            n.s = o.s < 0.0 ? 0.0 : (o.s > length ? length : o.s);
            if (o.kind == NoteOrderKind::Corner) {
                n.grade = o.grade;
                n.side = o.side;
            } else {
                n.marks = static_cast<std::uint16_t>(1u << static_cast<unsigned>(o.mark));
            }
            notes.push_back(n);
            return NoteResult::Applied;
        }
        case NoteOrderKind::Mark:
            if (notes.empty()) {
                return NoteResult::NoNote;
            }
            if (notes.back().s < car_s) {
                return NoteResult::Passed;
            }
            notes.back().marks = static_cast<std::uint16_t>(notes.back().marks |
                                                            (1u << static_cast<unsigned>(o.mark)));
            return NoteResult::Applied;
        case NoteOrderKind::Distance:
            if (notes.empty()) {
                return NoteResult::NoNote;
            }
            if (notes.back().s < car_s) {
                return NoteResult::Passed;
            }
            notes.back().distance = o.distance;
            return NoteResult::Applied;
        case NoteOrderKind::EraseLast:
            if (notes.empty()) {
                return NoteResult::NoNote;
            }
            erased_ids.push_back(notes.back().id);
            notes.pop_back();
            return NoteResult::Applied;
        case NoteOrderKind::CorrectNote: {
            const int i = find(o.s);
            if (i < 0) {
                return NoteResult::NoNote;
            }
            const Note old = notes[static_cast<std::size_t>(i)];
            if (old.s < car_s) {
                return NoteResult::Passed;
            }
            notes.erase(notes.begin() + i);
            Note n;
            n.id = next_id++;
            n.s = old.s;
            n.grade = o.grade;
            n.side = o.side;
            notes.push_back(n);
            return NoteResult::Applied;
        }
        case NoteOrderKind::EraseThis: {
            const int i = find(o.s);
            if (i < 0) {
                return NoteResult::NoNote;
            }
            erased_ids.push_back(notes[static_cast<std::size_t>(i)].id);
            notes.erase(notes.begin() + i);
            return NoteResult::Applied;
        }
        case NoteOrderKind::ClearAll: {
            if (notes.empty()) {
                return NoteResult::NoNote;
            }
            for (const Note& n : notes) {
                erased_ids.push_back(n.id);
            }
            notes.clear();
            return NoteResult::Applied;
        }
        }
        return NoteResult::Invalid;
    }

    // Las dos primeras por delante, por ancla y, a igual ancla, por llegada.
    NotesView view(double car_s) const {
        NotesView v;
        std::vector<Note> ahead;
        for (const Note& n : notes) {
            if (n.s >= car_s) {
                ahead.push_back(n);
            }
        }
        for (std::size_t i = 1; i < ahead.size(); ++i) { // inserción estable
            for (std::size_t j = i; j > 0 && ahead[j].s < ahead[j - 1].s; --j) {
                std::swap(ahead[j], ahead[j - 1]);
            }
        }
        v.ahead = static_cast<int>(ahead.size());
        if (!ahead.empty()) {
            v.has_next = true;
            v.next = ahead[0];
        }
        if (ahead.size() > 1) {
            v.has_after = true;
            v.after = ahead[1];
        }
        return v;
    }
};

NoteOrder random_order(rally::sim::Pcg32& rng, double length) {
    const std::uint32_t pick = rng.next_u32() % 100;
    const double s = static_cast<double>(rng.next_u32() % 100000) / 100000.0 * length;
    if (pick < 50) {
        return corner(s, static_cast<NoteGrade>(1 + rng.next_u32() % 7),
                      rng.next_u32() % 2 == 0 ? NoteSide::Left : NoteSide::Right);
    }
    if (pick < 58) {
        const NoteMark hazards[] = {NoteMark::Crest,   NoteMark::Jump,         NoteMark::Caution,
                                    NoteMark::DontCut, NoteMark::Bumps,        NoteMark::Rocks,
                                    NoteMark::Narrows, NoteMark::AdverseCamber};
        return hazard_order(s, hazards[rng.next_u32() % 8]);
    }
    if (pick < 70) {
        return mark_order(static_cast<NoteMark>(rng.next_u32() % kNoteMarkCount));
    }
    if (pick < 85) {
        return distance_order(counter_distance(static_cast<int>(rng.next_u32() % 100) * 10));
    }
    if (pick < 96) {
        return erase_last_order();
    }
    return clear_all_order();
}

// Sin vaciar ni borrar: solo curvas, peligros y marcas, para llenar la cola y pasarse de 256.
NoteOrder filling_order(rally::sim::Pcg32& rng, double length) {
    NoteOrder o = random_order(rng, length);
    while (o.kind == NoteOrderKind::EraseLast || o.kind == NoteOrderKind::ClearAll) {
        o = random_order(rng, length);
    }
    return o;
}

// Como random_order, y además «corregir» y «borrar esta» (un 15 %): la mitad con el ancla de una
// nota que existe (si no, solo se vería «sin nota»). `destructive` = false deja fuera «borrar
// esta».
NoteOrder ref_order(rally::sim::Pcg32& rng, double length, const std::vector<Note>& notes,
                    bool destructive) {
    if (rng.next_u32() % 100 < 15) {
        double s = static_cast<double>(rng.next_u32() % 100000) / 100000.0 * length;
        if (!notes.empty() && rng.next_u32() % 2 == 0) {
            s = notes[rng.next_u32() % notes.size()].s;
        }
        if (destructive && rng.next_u32() % 2 == 0) {
            return erase_this_order(s);
        }
        return corner_order(s, static_cast<NoteGrade>(1 + rng.next_u32() % 7),
                            rng.next_u32() % 2 == 0 ? NoteSide::Left : NoteSide::Right);
    }
    NoteOrder o = random_order(rng, length);
    while (!destructive &&
           (o.kind == NoteOrderKind::EraseLast || o.kind == NoteOrderKind::ClearAll)) {
        o = random_order(rng, length);
    }
    return o;
}

void check_same(const NoteQueue& q, const Model& m) {
    REQUIRE(q.size() == static_cast<int>(m.notes.size()));
    for (int i = 0; i < q.size(); ++i) {
        CHECK(q.at(i) == m.notes[static_cast<std::size_t>(i)]);
    }
}

} // namespace

TEST_CASE("notes: each order does what the design says") {
    NoteQueue q;
    q.reset(1000.0);

    // Casos límite con la cola vacía: no hacen nada.
    CHECK(q.apply(mark_order(NoteMark::Tightens), 0.0).result == NoteResult::NoNote);
    CHECK(q.apply(distance_order(counter_distance(80)), 0.0).result == NoteResult::NoNote);
    CHECK(q.apply(clear_all_order(), 0.0).result == NoteResult::NoNote);
    CHECK(q.apply(erase_last_order(), 0.0).result == NoteResult::NoNote);
    CHECK(q.size() == 0);
    CHECK(q.revision() == 4); // se cuentan aunque no hagan nada
    CHECK(q.last_result() == NoteResult::NoNote);

    // Curva.
    NoteApplied a = q.apply(corner(100.0, NoteGrade::G3, NoteSide::Left), 0.0);
    CHECK(a.result == NoteResult::Applied);
    REQUIRE(a.has_note);
    CHECK(a.note.id == 1);
    CHECK(a.note.s == 100.0);
    CHECK(a.note.grade == NoteGrade::G3);
    CHECK(a.note.side == NoteSide::Left);
    CHECK(a.note.marks == 0);
    CHECK(a.note.distance.kind == DistanceKind::None);

    // Modificadores a la última: se acumulan y repetir uno no cambia nada.
    q.apply(mark_order(NoteMark::Tightens), 0.0);
    q.apply(mark_order(NoteMark::Long), 0.0);
    a = q.apply(mark_order(NoteMark::Tightens), 0.0);
    CHECK(a.result == NoteResult::Applied);
    CHECK(q.last().marks == (mark_bit(NoteMark::Tightens) | mark_bit(NoteMark::Long)));
    CHECK(q.last().grade == NoteGrade::G3);

    // Distancia a la última, y una segunda la sustituye.
    q.apply(distance_order(counter_distance(20)), 0.0);
    q.apply(distance_order(counter_distance(0)), 0.0);
    CHECK(q.last().distance.kind == DistanceKind::Metres); // 0 m = «y»
    CHECK(q.last().distance.metres == 0);
    CHECK(distance_text(q.last().distance) == "y");
    q.apply(distance_order(counter_distance(990)), 0.0);
    CHECK(q.last().distance.kind == DistanceKind::Metres);
    CHECK(q.last().distance.metres == 990);
    CHECK(q.last().distance.source == DistanceSource::Counter);
    q.apply(distance_order(counter_distance(0)), 0.0);
    CHECK(q.last().distance.metres == 0);
    CHECK(q.last().distance.kind == DistanceKind::Metres);

    // Peligro solo, y dos notas en la misma ancla: las dos, en orden de llegada.
    a = q.apply(hazard_order(100.0, NoteMark::Crest), 0.0);
    REQUIRE(a.has_note);
    CHECK(a.note.grade == NoteGrade::None);
    CHECK(a.note.side == NoteSide::None);
    CHECK(a.note.marks == mark_bit(NoteMark::Crest));
    REQUIRE(q.size() == 2);
    CHECK(q.at(0).id == 1);
    CHECK(q.at(1).id == 2);
    CHECK(q.at(0).s == q.at(1).s);
    // Un modificador y una distancia valen también sobre un peligro solo: el juego no filtra.
    q.apply(mark_order(NoteMark::Caution), 0.0);
    CHECK(q.last().marks == (mark_bit(NoteMark::Crest) | mark_bit(NoteMark::Caution)));

    // Borrar la última: la quita y la deja para tachar, una vez.
    CHECK(q.erased_total() == 0);
    a = q.apply(erase_last_order(), 0.0);
    CHECK(a.result == NoteResult::Applied);
    CHECK(a.erased == 1);
    CHECK(a.note.id == 2);
    CHECK(q.size() == 1);
    CHECK(q.erased_total() == 1);
    CHECK(q.erased(0).id == 2);

    // Vaciar quita todas, las de delante y las ya pasadas por el coche.
    q.apply(corner(300.0, NoteGrade::G5, NoteSide::Right), 0.0);
    q.apply(corner(500.0, NoteGrade::Hairpin, NoteSide::Right), 0.0);
    CHECK(q.view(250.0).ahead == 2);
    a = q.apply(clear_all_order(), 250.0);
    CHECK(a.result == NoteResult::Applied);
    CHECK(a.erased == 3); // la de 100 m (ya pasada) también
    CHECK(q.size() == 0);
    CHECK_FALSE(q.has_last());
    CHECK(q.erased_total() == 4);
    // Recolocado por detrás: no reaparece ninguna.
    CHECK(q.view(0.0).ahead == 0);
    CHECK_FALSE(q.view(0.0).has_next);
    // Vaciar sin notas: el resultado es el de «sin nota», no «ok».
    a = q.apply(clear_all_order(), 250.0);
    CHECK(a.result == NoteResult::NoNote);
    CHECK(a.erased == 0);
    CHECK_FALSE(a.has_note);
    CHECK(q.last_result() == NoteResult::NoNote);
    CHECK(q.erased_total() == 4);

    // reset(): ids, revisión y borradas vuelven a empezar.
    q.reset(500.0);
    CHECK(q.size() == 0);
    CHECK(q.revision() == 0);
    CHECK(q.erased_total() == 0);
    CHECK(q.apply(corner(1.0, NoteGrade::G1, NoteSide::Left), 0.0).note.id == 1);
}

TEST_CASE("notes: invalid orders are rejected and change nothing") {
    NoteQueue q;
    q.reset(1000.0);
    q.apply(corner(10.0, NoteGrade::G4, NoteSide::Right), 0.0);
    const Note before = q.last();
    const double nan = std::numeric_limits<double>::quiet_NaN();
    const double inf = std::numeric_limits<double>::infinity();
    NoteDistance far = counter_distance(10);
    far.metres = 991;
    NoteDistance no_source = counter_distance(80);
    no_source.source = DistanceSource::None;
    NoteDistance not_ten = counter_distance(10);
    not_ten.metres = 5;
    NoteDistance not_ten_big = counter_distance(10);
    not_ten_big.metres = 985;
    NoteDistance too_far = counter_distance(10);
    too_far.metres = 1000;
    NoteDistance none_with_metres;
    none_with_metres.metres = 10;
    const NoteOrder bad[] = {
        corner(10.0, NoteGrade::None, NoteSide::Left),
        corner(10.0, static_cast<NoteGrade>(8), NoteSide::Left),
        corner(10.0, NoteGrade::G2, NoteSide::None),
        corner(nan, NoteGrade::G2, NoteSide::Left),
        corner(inf, NoteGrade::G2, NoteSide::Left),
        hazard_order(10.0, NoteMark::Long), // «larga» no es un peligro
        hazard_order(nan, NoteMark::Jump),
        mark_order(static_cast<NoteMark>(kNoteMarkCount)),
        hazard_order(10.0, static_cast<NoteMark>(kNoteMarkCount)),
        hazard_order(10.0, NoteMark::Opens), // «se abre» es un modificador
        distance_order(far),
        distance_order(no_source),
        distance_order(not_ten),
        distance_order(not_ten_big),
        distance_order(too_far),
        distance_order(none_with_metres),
    };
    for (const NoteOrder& o : bad) {
        CHECK_FALSE(valid(o));
        const NoteApplied a = q.apply(o, 0.0);
        CHECK(a.result == NoteResult::Invalid);
        CHECK_FALSE(a.has_note);
    }
    CHECK(q.size() == 1);
    CHECK(q.last() == before);
    CHECK(q.erased_total() == 0);
}

TEST_CASE("notes: the anchor is clamped to the stage and nothing else changes") {
    NoteQueue q;
    q.reset(1077.7);
    NoteApplied a = q.apply(corner(-3.0, NoteGrade::G2, NoteSide::Left), 0.0);
    CHECK(a.note.s == 0.0);
    CHECK(a.note.grade == NoteGrade::G2);
    CHECK(a.note.side == NoteSide::Left);
    a = q.apply(corner(5000.0, NoteGrade::G6, NoteSide::Right), 0.0);
    CHECK(a.note.s == 1077.7);
    CHECK(a.note.grade == NoteGrade::G6);
    a = q.apply(hazard_order(1077.7, NoteMark::Jump), 0.0);
    CHECK(a.note.s == 1077.7); // dentro del tramo: tal cual, bit a bit
    a = q.apply(corner(123.456789, NoteGrade::G4, NoteSide::Left), 0.0);
    CHECK(a.note.s == 123.456789);
}

TEST_CASE("notes: next and after for a car that advances, jumps ahead and goes back") {
    NoteQueue q;
    q.reset(2000.0);
    q.apply(corner(100.0, NoteGrade::G3, NoteSide::Right), 0.0);
    q.apply(corner(390.0, NoteGrade::G2, NoteSide::Left), 0.0);
    q.apply(corner(520.0, NoteGrade::G4, NoteSide::Right), 0.0);

    NotesView v = q.view(-5.0); // antes de la línea
    CHECK(v.ahead == 3);
    CHECK(v.next.s == 100.0);
    CHECK(v.after.s == 390.0);

    // Avanzando: la fila corre al pasar el ancla (una nota en `s` exacta aún está por delante).
    v = q.view(100.0);
    CHECK(v.next.s == 100.0);
    v = q.view(101.0);
    CHECK(v.ahead == 2);
    CHECK(v.next.s == 390.0);
    CHECK(v.after.s == 520.0);
    v = q.view(450.0);
    CHECK(v.ahead == 1);
    CHECK(v.has_next);
    CHECK_FALSE(v.has_after);
    CHECK(v.next.s == 520.0);

    // Atajo: salta hacia delante, pasa varias de golpe.
    v = q.view(600.0);
    CHECK(v.ahead == 0);
    CHECK_FALSE(v.has_next);
    CHECK_FALSE(v.has_after);

    // Recolocación por detrás: las notas reaparecen, no se gastaron.
    v = q.view(50.0);
    CHECK(v.ahead == 3);
    CHECK(v.next.s == 100.0);
    CHECK(v.after.s == 390.0);

    // Una nota anclada por detrás del coche (el cursor llega con retraso): se acepta, no sale en
    // la vista, no cuenta y reaparece al volver atrás.
    const NoteApplied a = q.apply(corner(200.0, NoteGrade::G5, NoteSide::Left), 300.0);
    CHECK(a.result == NoteResult::Applied);
    v = q.view(300.0);
    CHECK(v.ahead == 2);
    CHECK(v.next.s == 390.0);
    v = q.view(150.0);
    CHECK(v.ahead == 3);
    CHECK(v.next.s == 200.0); // por ancla, no por llegada
    CHECK(v.after.s == 390.0);

    // A igual ancla, la que llegó antes va primero.
    q.reset(2000.0);
    q.apply(corner(100.0, NoteGrade::G1, NoteSide::Left), 0.0);
    q.apply(corner(100.0, NoteGrade::G6, NoteSide::Right), 0.0);
    v = q.view(0.0);
    CHECK(v.next.grade == NoteGrade::G1);
    CHECK(v.after.grade == NoteGrade::G6);
}

TEST_CASE("notes: events are seen exactly once however late the panel asks") {
    for (const int period : {1, 7, 50}) {
        INFO("el panel pregunta cada ", period, " órdenes");
        rally::sim::Pcg32 rng(77, 5);
        NoteQueue q;
        Model model;
        const double length = 3000.0;
        q.reset(length);
        model.length = length;

        std::uint32_t seen_erased = 0;
        std::vector<std::uint32_t> panel_erased;
        std::vector<std::uint32_t> panel_next; // ids que el panel vio como «nueva»
        std::vector<std::uint32_t> dense_next; // lo mismo, preguntando tras cada orden
        std::uint32_t last_next = 0, last_dense = 0;
        double car_s = -5.0;
        for (int i = 1; i <= 600; ++i) {
            car_s += 4.0; // el coche avanza
            const NoteOrder o = random_order(rng, length);
            model.apply(o, car_s);
            q.apply(o, car_s);
            const NotesView v = q.view(car_s);
            const std::uint32_t dense_id = v.has_next ? v.next.id : 0;
            if (dense_id != last_dense) {
                dense_next.push_back(dense_id);
                last_dense = dense_id;
            }
            if (i % period == 0) {
                const std::uint32_t id = v.has_next ? v.next.id : 0;
                if (id != last_next) {
                    panel_next.push_back(id);
                    last_next = id;
                }
                REQUIRE(q.erased_total() - seen_erased <= static_cast<std::uint32_t>(kMaxNotes));
                for (; seen_erased < q.erased_total(); ++seen_erased) {
                    panel_erased.push_back(q.erased(seen_erased).id);
                }
            }
        }
        // Todas las borradas, una vez cada una y en orden (las del modelo, no las de la cola).
        std::uint32_t pending = q.erased_total();
        for (; seen_erased < pending; ++seen_erased) {
            panel_erased.push_back(q.erased(seen_erased).id);
        }
        CHECK(panel_erased == model.erased_ids);
        CHECK(model.erased_ids.size() > 10); // el test ejercita el caso
        // Las notas nuevas: una subsecuencia de las que vería quien pregunta siempre, sin repetir
        // dos veces seguidas la misma.
        std::size_t at = 0;
        for (std::size_t k = 0; k < panel_next.size(); ++k) {
            if (k > 0) {
                CHECK(panel_next[k] != panel_next[k - 1]);
            }
            while (at < dense_next.size() && dense_next[at] != panel_next[k]) {
                ++at;
            }
            CHECK(at < dense_next.size());
            ++at;
        }
        CHECK(panel_next.size() >= 1);
    }

    // Un vaciado de 256 notas se ve entero.
    NoteQueue q;
    q.reset(5000.0);
    for (int i = 0; i < kMaxNotes; ++i) {
        q.apply(corner(1000.0 + i, NoteGrade::G3, NoteSide::Left), 0.0);
    }
    const NoteApplied a = q.apply(clear_all_order(), 0.0);
    CHECK(a.erased == kMaxNotes);
    CHECK(q.erased_total() == static_cast<std::uint32_t>(kMaxNotes));
    for (std::uint32_t i = 0; i < q.erased_total(); ++i) {
        CHECK(q.erased(i).id == i + 1);
    }
}

TEST_CASE("notes: a full queue drops the note that arrived first, by arrival and not by anchor") {
    NoteQueue q;
    q.reset(5000.0);
    // La primera en llegar tiene el ancla mayor y va por delante del coche; las otras 255 van por
    // detrás de él: se distingue la llegada del ancla.
    CHECK(q.apply(corner(4000.0, NoteGrade::G1, NoteSide::Left), 3000.0).note.id == 1);
    for (int i = 1; i < kMaxNotes; ++i) {
        CHECK(q.apply(corner(i, NoteGrade::G4, NoteSide::Right), 3000.0).result ==
              NoteResult::Applied);
    }
    CHECK(q.size() == kMaxNotes);
    CHECK(q.erased_total() == 0);
    const std::uint32_t revision = q.revision();
    NoteApplied a = q.apply(corner(300.0, NoteGrade::G2, NoteSide::Left), 3000.0);
    CHECK(a.result == NoteResult::Applied);
    REQUIRE(a.has_note);
    CHECK(a.note.id == 257);
    CHECK(a.erased == 1);
    CHECK(q.size() == kMaxNotes);
    CHECK(q.revision() == revision + 1);
    CHECK(q.last_result() == NoteResult::Applied);
    REQUIRE(q.erased_total() == 1);
    CHECK(q.erased(q.erased_total() - 1).id == 1); // la primera, aunque estaba por delante
    CHECK(q.erased(q.erased_total() - 1).s == 4000.0);
    CHECK(q.at(0).id == 2);
    CHECK(q.last().id == 257);
    CHECK_FALSE(q.view(3000.0).has_next); // ya no queda nada por delante del coche
    // Un modificador posterior cae en la nueva.
    q.apply(mark_order(NoteMark::Opens), 300.0); // coche antes del ancla de la nueva (300)
    CHECK(q.last().id == 257);
    CHECK(q.last().marks == mark_bit(NoteMark::Opens));
    // Un peligro suelto con la cola llena también echa a la primera.
    a = q.apply(hazard_order(10.0, NoteMark::Bumps), 3000.0);
    CHECK(a.result == NoteResult::Applied);
    CHECK(a.erased == 1);
    CHECK(a.note.id == 258);
    CHECK(q.erased_total() == 2);
    CHECK(q.erased(1).id == 2);
    CHECK(q.size() == kMaxNotes);
    // Y borrar la última sigue funcionando.
    CHECK(q.apply(erase_last_order(), 3000.0).erased == 1);
    CHECK(q.size() == kMaxNotes - 1);
}

TEST_CASE("notes: clearing a full queue shows all 256 erased notes once each") {
    NoteQueue q;
    q.reset(5000.0);
    for (int i = 0; i < kMaxNotes; ++i) {
        q.apply(corner(1000.0 + i, NoteGrade::G3, NoteSide::Left), 0.0);
    }
    const NoteApplied a = q.apply(clear_all_order(), 5000.0);
    CHECK(a.erased == kMaxNotes);
    CHECK(q.erased_total() == static_cast<std::uint32_t>(kMaxNotes));
    for (std::uint32_t i = 0; i < q.erased_total(); ++i) {
        CHECK(q.erased(i).id == i + 1);
    }
}

TEST_CASE("notes: the eight hazards and the three modifiers") {
    int hazards = 0;
    for (int m = 0; m < kNoteMarkCount; ++m) {
        const NoteMark mark = static_cast<NoteMark>(m);
        const bool modifier =
            mark == NoteMark::Tightens || mark == NoteMark::Opens || mark == NoteMark::Long;
        CHECK(is_hazard(mark) == !modifier);
        hazards += is_hazard(mark) ? 1 : 0;
        CHECK(valid(hazard_order(1.0, mark)) == !modifier);
        CHECK(valid(mark_order(mark)));
    }
    CHECK(hazards == 8);
    // Cada peligro solo llega a la cola y usa su bit.
    NoteQueue q;
    q.reset(100.0);
    for (int m = 0; m < kNoteMarkCount; ++m) {
        const NoteMark mark = static_cast<NoteMark>(m);
        if (is_hazard(mark)) {
            const NoteApplied a = q.apply(hazard_order(10.0, mark), 0.0);
            CHECK(a.result == NoteResult::Applied);
            CHECK(a.note.marks == mark_bit(mark));
        }
    }
    CHECK(q.size() == 8);
    // «Se cierra» y «no cortes» a una curva: los dos bits.
    q.reset(100.0);
    q.apply(corner(10.0, NoteGrade::G2, NoteSide::Left), 0.0);
    q.apply(mark_order(NoteMark::DontCut), 0.0);
    q.apply(mark_order(NoteMark::Tightens), 0.0);
    CHECK(q.last().marks == (mark_bit(NoteMark::DontCut) | mark_bit(NoteMark::Tightens)));
    CHECK(note_call_text(q.last()) == "2 izquierda se cierra no cortes");
}

TEST_CASE("notes: distance is 0 (y) or 10 to 990 metres in tens, the rest is rejected") {
    NoteQueue q;
    q.reset(1000.0);
    q.apply(corner(10.0, NoteGrade::G3, NoteSide::Left), 0.0);
    for (int m = 0; m <= 990; m += 10) {
        const NoteApplied a = q.apply(distance_order(counter_distance(m)), 0.0);
        CHECK(a.result == NoteResult::Applied);
        CHECK(q.last().distance.metres == m);
        CHECK(distance_text(q.last().distance) == (m == 0 ? std::string("y") : std::to_string(m)));
    }
    const Note before = q.last();
    for (const int bad : {5, 85, 991, 995, 1000, 1010}) {
        NoteDistance d = counter_distance(10);
        d.metres = static_cast<std::uint16_t>(bad);
        CHECK_FALSE(valid(d));
        CHECK(q.apply(distance_order(d), 0.0).result == NoteResult::Invalid);
    }
    CHECK(q.last() == before);
    // El contador acota pero no redondea: el juego no elige por el copiloto.
    CHECK(counter_distance(2000).metres == 990);
    CHECK(counter_distance(-4).metres == 0);
    CHECK(counter_distance(85).metres == 85);
    CHECK_FALSE(valid(counter_distance(85)));
}

TEST_CASE("notes: a distance source above the counter is rejected") {
    NoteDistance d = counter_distance(30);
    CHECK(valid(d));
    d.source = static_cast<DistanceSource>(2); // la rueda del lote 7
    CHECK_FALSE(valid(d));
}

TEST_CASE("notes: applying orders and asking the queue make no allocations") {
    rally::sim::Pcg32 rng(5, 9);
    NoteQueue q;
    q.reset(2000.0);
    std::vector<NoteOrder> orders;
    for (int i = 0; i < 10000; ++i) {
        orders.push_back(random_order(rng, 2000.0));
    }
    const std::uint64_t before = rally::tests::global_new_count();
    int ahead = 0;
    for (int i = 0; i < 10000; ++i) {
        q.apply(orders[static_cast<std::size_t>(i)], static_cast<double>(i % 2000));
        ahead += q.view(static_cast<double>((i * 7) % 2000)).ahead;
        ahead += static_cast<int>(q.erased_total() & 1u);
        if (q.size() > 0 && i % 5 == 0) {
            const double anchor = q.at(i % q.size()).s;
            const NoteOrder extra = i % 2 == 0
                                        ? correct_order(anchor, NoteGrade::G3, NoteSide::Left)
                                        : erase_this_order(anchor);
            q.apply(extra, static_cast<double>(i % 1000));
        }
    }
    // Con la cola llena cada curva o peligro desaloja y desplaza 255 notas: tampoco reserva.
    q.reset(2000.0);
    for (int i = 0; i < 1000; ++i) {
        const NoteOrder o = filling_order(rng, 2000.0);
        q.apply(o, 0.0);
        ahead += static_cast<int>(q.erased_total() & 1u);
    }
    CHECK(rally::tests::global_new_count() == before);
    CHECK(ahead > 0);
    CHECK(q.erased_total() >= 44); // el desalojo se ha ejercitado
}

TEST_CASE("notes: the game never changes a note (300 random orders against a reference)") {
    for (const std::uint64_t seed : {1u, 2u, 3u}) {
        rally::sim::Pcg32 rng(seed, 11);
        NoteQueue q;
        Model m;
        q.reset(1500.0);
        m.length = 1500.0;
        double car_s = 0.0;
        for (int i = 0; i < 300; ++i) {
            car_s = static_cast<double>(rng.next_u32() % 1500);
            const NoteOrder o = ref_order(rng, 1500.0, m.notes, true);
            const NoteResult expected = m.apply(o, car_s);
            const NoteApplied got = q.apply(o, car_s);
            REQUIRE(got.result == expected);
            check_same(q, m);
            const NotesView v = q.view(car_s);
            const NotesView ref = m.view(car_s);
            CHECK(v.ahead == ref.ahead);
            CHECK(v.has_next == ref.has_next);
            CHECK(v.has_after == ref.has_after);
            if (v.has_next) {
                CHECK(v.next == ref.next);
            }
            if (v.has_after) {
                CHECK(v.after == ref.after);
            }
        }
        REQUIRE(q.erased_total() == m.erased_ids.size());
        for (std::uint32_t i = 0; i < q.erased_total(); ++i) {
            CHECK(q.erased(i).id == m.erased_ids[i]);
        }
    }
}

TEST_CASE("notes: a full queue matches the reference (600 orders without clearing)") {
    rally::sim::Pcg32 rng(21, 3);
    NoteQueue q;
    Model m;
    q.reset(1500.0);
    m.length = 1500.0;
    for (int i = 0; i < 600; ++i) {
        const NoteOrder o = ref_order(rng, 1500.0, m.notes, false);
        const NoteResult expected = m.apply(o, 0.0);
        REQUIRE(q.apply(o, 0.0).result == expected);
        check_same(q, m);
    }
    CHECK(q.size() == kMaxNotes);
    REQUIRE(q.erased_total() == m.erased_ids.size());
    CHECK(q.erased_total() > 100);
    for (std::uint32_t i = 0; i < q.erased_total(); ++i) {
        CHECK(q.erased(i).id == m.erased_ids[i]);
    }
}

TEST_CASE("notes: the text of a note") {
    auto make = [](NoteGrade g, NoteSide s, std::uint16_t marks, NoteDistance d) {
        Note n;
        n.id = 1;
        n.grade = g;
        n.side = s;
        n.marks = marks;
        n.distance = d;
        return n;
    };
    const NoteDistance none;
    CHECK(note_text(make(NoteGrade::G3, NoteSide::Left, mark_bit(NoteMark::Long),
                         counter_distance(80))) == "3 izquierda larga 80");
    CHECK(note_text(make(NoteGrade::Hairpin, NoteSide::Right, 0, none)) == "H derecha");
    CHECK(note_text(make(NoteGrade::None, NoteSide::None, mark_bit(NoteMark::Caution), none)) ==
          "cuidado");
    CHECK(note_text(make(NoteGrade::G6, NoteSide::Right, mark_bit(NoteMark::Crest), none)) ==
          "6 derecha cresta");
    CHECK(note_text(make(NoteGrade::G6, NoteSide::Right, mark_bit(NoteMark::Crest),
                         counter_distance(0))) == "6 derecha cresta y");
    CHECK(note_text(make(NoteGrade::G2, NoteSide::Left,
                         mark_bit(NoteMark::Tightens) | mark_bit(NoteMark::DontCut),
                         counter_distance(300))) == "2 izquierda se cierra no cortes 300");
    CHECK(note_text(make(NoteGrade::G1, NoteSide::Right, mark_bit(NoteMark::Opens), none)) ==
          "1 derecha se abre");
    CHECK(note_text(make(NoteGrade::G4, NoteSide::Left, 0, counter_distance(0))) ==
          "4 izquierda y");
    CHECK(note_text(make(NoteGrade::G5, NoteSide::Right, 0, counter_distance(200))) ==
          "5 derecha 200");
    // Los ocho peligros, en el orden fijo del texto.
    CHECK(note_call_text(make(NoteGrade::None, NoteSide::None, 0x7FF, none)) ==
          "se cierra se abre larga cresta salto cuidado no cortes baches piedras se estrecha "
          "contraperalte");
    CHECK(note_text(make(NoteGrade::None, NoteSide::None,
                         mark_bit(NoteMark::Jump) | mark_bit(NoteMark::Crest),
                         counter_distance(990))) == "cresta salto 990");
    CHECK(note_call_text(make(NoteGrade::G3, NoteSide::Left, 0, counter_distance(50))) ==
          "3 izquierda");
    CHECK(distance_text(none) == "");
    CHECK(distance_text(counter_distance(0)) == "y");
    CHECK(distance_text(counter_distance(100)) == "100");
    CHECK(counter_distance(2000).metres == 990);
    CHECK(counter_distance(-4).metres == 0);
}

TEST_CASE("notes: real distance in lazadas against the plan by hand") {
    rally::sim::StageAxis axis;
    const rally::sim::StageParseResult r =
        rally::sim::StageAxis::parse(rally::tests::lazadas_stage_text(), axis);
    INFO(r.error);
    REQUIRE(r.ok);
    const std::vector<DirectionChange> c = direction_changes(axis);
    REQUIRE(c.size() == 6);
    double metres = -1.0;
    // Del final de cada cambio al principio del siguiente, con la aritmética de [plan]:
    // 390−250, 520−520, 730−650, 70 de recta entre las dos horquillas, 50 de la salida.
    const double expected[5] = {140.0, 0.0, 80.0, 70.0, 50.0};
    for (std::size_t i = 0; i < 5; ++i) {
        INFO("cambio ", i + 1);
        REQUIRE(real_distance_after(c, c[i].s_start, metres));
        CHECK(std::abs(metres - expected[i]) <= 1e-6);
    }
    // El último cambio no tiene siguiente.
    CHECK_FALSE(real_distance_after(c, c[5].s_start, metres));
    // Un ancla en plena recta toma el cambio más cercano: a 50 m del 1 y a 90 m del 2.
    REQUIRE(real_distance_after(c, 300.0, metres));
    CHECK(std::abs(metres - 140.0) <= 1e-6);
    // Un ancla dentro de un cambio.
    REQUIRE(real_distance_after(c, 0.5 * (c[0].s_start + c[0].s_end), metres));
    CHECK(std::abs(metres - 140.0) <= 1e-6);
    // Sin cambios no hay distancia real.
    CHECK_FALSE(real_distance_after(std::vector<DirectionChange>{}, 10.0, metres));
}

// ---- Corregir una nota y borrar esta (lote 10) ----

namespace {

NoteQueue three_notes() {
    NoteQueue q;
    q.reset(1000.0);
    q.apply(corner(100.0, NoteGrade::G3, NoteSide::Left), 0.0);
    q.apply(corner(200.0, NoteGrade::G4, NoteSide::Right), 0.0);
    q.apply(corner(300.0, NoteGrade::G5, NoteSide::Left), 0.0);
    q.apply(mark_order(NoteMark::Long), 0.0);
    q.apply(distance_order(counter_distance(80)), 0.0);
    return q;
}

} // namespace

TEST_CASE("notes: correct changes that note, sends it to the end and nothing else") {
    NoteQueue q = three_notes();
    const Note first = q.at(0);
    const Note second = q.at(1);
    const Note third = q.at(2);
    REQUIRE(third.id == 3);
    CHECK(q.erased_total() == 0);

    const NoteApplied a = q.apply(correct_order(200.0, NoteGrade::G1, NoteSide::Left), 50.0);
    CHECK(a.result == NoteResult::Applied);
    CHECK(a.erased == 0);
    REQUIRE(a.has_note);
    REQUIRE(a.has_old);
    CHECK(a.old_note == second);
    CHECK(a.note.id == 4); // llegada nueva: el id siguiente
    CHECK(a.note.s == 200.0);
    CHECK(a.note.grade == NoteGrade::G1);
    CHECK(a.note.side == NoteSide::Left);
    CHECK(a.note.marks == 0);
    CHECK(a.note.distance.kind == DistanceKind::None);
    REQUIRE(q.size() == 3);
    CHECK(q.at(0) == first);
    CHECK(q.at(1) == third);
    CHECK(q.at(2) == a.note);
    CHECK(q.erased_total() == 0); // no es un borrado
    CHECK(q.last_result() == NoteResult::Applied);

    // Un modificador y una distancia que se canten después van a la corregida.
    q.apply(mark_order(NoteMark::Opens), 50.0);
    q.apply(distance_order(counter_distance(40)), 50.0);
    CHECK(q.last().id == 4);
    CHECK(q.last().marks == mark_bit(NoteMark::Opens));
    CHECK(q.last().distance.metres == 40);
    CHECK(q.at(1) == third);
}

TEST_CASE("notes: correct turns a hazard-only note into a corner and keeps the anchor") {
    NoteQueue q;
    q.reset(500.0);
    q.apply(hazard_order(123.4567, NoteMark::Crest), 0.0);
    const NoteApplied a = q.apply(correct_order(123.457, NoteGrade::G2, NoteSide::Right), 0.0);
    CHECK(a.result == NoteResult::Applied);
    CHECK(a.note.s == 123.4567); // conserva su ancla sin cuantizar
    CHECK(a.note.marks == 0);
    CHECK(note_text(a.note) == "2 derecha");
}

TEST_CASE("notes: erase this removes that note and counts as erased") {
    NoteQueue q = three_notes();
    const NoteApplied a = q.apply(erase_this_order(200.0), 0.0);
    CHECK(a.result == NoteResult::Applied);
    CHECK(a.erased == 1);
    REQUIRE(a.has_note);
    CHECK(a.note.id == 2);
    REQUIRE(q.size() == 2);
    CHECK(q.at(0).id == 1);
    CHECK(q.at(1).id == 3);
    CHECK(q.erased_total() == 1);
    CHECK(q.erased(0).id == 2);
    // «Borrar la última» sigue quitando la última.
    q.apply(erase_last_order(), 0.0);
    REQUIRE(q.size() == 1);
    CHECK(q.at(0).id == 1);
    CHECK(q.erased(1).id == 3);
}

TEST_CASE("notes: erase this of the last note sends the next modifier to the new last") {
    NoteQueue q = three_notes();
    q.apply(erase_this_order(300.0), 0.0);
    const NoteApplied a = q.apply(mark_order(NoteMark::Caution), 0.0);
    CHECK(a.result == NoteResult::Applied);
    CHECK(q.last().id == 2);
    CHECK(q.last().marks == mark_bit(NoteMark::Caution));
}

TEST_CASE("notes: erase last right after a correction removes the corrected note") {
    NoteQueue q = three_notes();
    const NoteApplied c = q.apply(correct_order(100.0, NoteGrade::G6, NoteSide::Right), 0.0);
    const NoteApplied e = q.apply(erase_last_order(), 0.0);
    CHECK(e.note.id == c.note.id);
    CHECK(q.size() == 2);
}

TEST_CASE("notes: no note with that anchor, an empty queue, and a cleared queue") {
    NoteQueue q;
    q.reset(1000.0);
    CHECK(q.apply(correct_order(10.0, NoteGrade::G1, NoteSide::Left), 0.0).result ==
          NoteResult::NoNote);
    CHECK(q.apply(erase_this_order(10.0), 0.0).result == NoteResult::NoNote);
    q = three_notes();
    // La más cercana no cuenta: 2 mm más allá no es la misma ancla en mm.
    CHECK(q.apply(correct_order(100.002, NoteGrade::G1, NoteSide::Left), 0.0).result ==
          NoteResult::NoNote);
    CHECK(q.apply(erase_this_order(150.0), 0.0).result == NoteResult::NoNote);
    CHECK(q.size() == 3);
    q.apply(clear_all_order(), 0.0);
    CHECK(q.apply(correct_order(100.0, NoteGrade::G1, NoteSide::Left), 0.0).result ==
          NoteResult::NoNote);
    CHECK(q.apply(erase_this_order(100.0), 0.0).result == NoteResult::NoNote);
    // Sin nota, el coche pasado no cambia el resultado: sin nota, no «ya pasada».
    CHECK(q.apply(correct_order(100.0, NoteGrade::G1, NoteSide::Left), 500.0).result ==
          NoteResult::NoNote);
}

TEST_CASE("notes: correct of a passed note is refused, with the edge cases") {
    NoteQueue q = three_notes(); // 100, 200, 300
    const Note before = q.at(1);
    // Coche en el ancla: se aplica. Un milímetro más allá: ya pasada.
    NoteApplied a = q.apply(correct_order(200.0, NoteGrade::G2, NoteSide::Left), 200.0);
    CHECK(a.result == NoteResult::Applied);
    q = three_notes();
    a = q.apply(correct_order(200.0, NoteGrade::G2, NoteSide::Left), 200.001);
    CHECK(a.result == NoteResult::Passed);
    CHECK_FALSE(a.has_note);
    REQUIRE(a.has_old);
    CHECK(a.old_note == before);
    CHECK(q.at(1) == before); // no cambia nada
    CHECK(q.size() == 3);
    CHECK(q.last_result() == NoteResult::Passed);
    CHECK(q.erased_total() == 0);
    // Coche recolocado por detrás: vuelve a aplicarse.
    a = q.apply(correct_order(200.0, NoteGrade::G2, NoteSide::Left), 50.0);
    CHECK(a.result == NoteResult::Applied);
    // «Borrar esta» quita también una nota ya pasada.
    q = three_notes();
    a = q.apply(erase_this_order(100.0), 900.0);
    CHECK(a.result == NoteResult::Applied);
    CHECK(q.size() == 2);
}

TEST_CASE("notes: results are checked in order: invalid, no note, passed") {
    NoteQueue q = three_notes();
    // Grado o lado None sobre un ancla que existe: no válida.
    CHECK(q.apply(correct_order(200.0, NoteGrade::None, NoteSide::Left), 0.0).result ==
          NoteResult::Invalid);
    CHECK(q.apply(correct_order(200.0, NoteGrade::G3, NoteSide::None), 0.0).result ==
          NoteResult::Invalid);
    CHECK(q.apply(correct_order(std::numeric_limits<double>::quiet_NaN(), NoteGrade::G3,
                                NoteSide::Left),
                  0.0)
              .result == NoteResult::Invalid);
    CHECK(q.apply(erase_this_order(std::numeric_limits<double>::infinity()), 0.0).result ==
          NoteResult::Invalid);
    // Sin nota con ese ancla y el coche pasado: sin nota.
    CHECK(q.apply(correct_order(250.0, NoteGrade::G3, NoteSide::Left), 900.0).result ==
          NoteResult::NoNote);
    CHECK(q.size() == 3);
}

TEST_CASE("notes: with several notes on one anchor the last to arrive is the one") {
    NoteQueue q;
    q.reset(1000.0);
    q.apply(corner(100.0001, NoteGrade::G1, NoteSide::Left), 0.0);  // id 1
    q.apply(corner(300.0, NoteGrade::G2, NoteSide::Left), 0.0);     // id 2
    q.apply(corner(100.0004, NoteGrade::G3, NoteSide::Right), 0.0); // id 3, mismo mm
    NoteApplied a = q.apply(correct_order(100.0, NoteGrade::G6, NoteSide::Left), 0.0);
    CHECK(a.result == NoteResult::Applied);
    CHECK(a.old_note.id == 3);
    CHECK(q.at(0).id == 1);
    CHECK(q.at(0).grade == NoteGrade::G1); // la primera no se toca
    CHECK(q.at(1).id == 2);
    q.apply(erase_this_order(100.0), 0.0); // quita la corregida (id 4)
    CHECK(q.size() == 2);
    a = q.apply(erase_this_order(100.0), 0.0);
    CHECK(a.note.id == 1);
    CHECK(q.size() == 1);
}

TEST_CASE("notes: anchors clamped to the stage compare in mm like on the wire") {
    NoteQueue q;
    q.reset(1234.5678);
    q.apply(corner(5000.0, NoteGrade::G2, NoteSide::Left), 0.0); // acotada a 1234.5678
    q.apply(corner(-7.0, NoteGrade::G3, NoteSide::Right), 0.0);  // acotada a 0
    CHECK(q.at(0).s == 1234.5678);
    // La tablet recibe 1234.568 y pide con eso.
    CHECK(q.apply(correct_order(1234.568, NoteGrade::G1, NoteSide::Right), 0.0).result ==
          NoteResult::Applied);
    CHECK(q.apply(erase_this_order(0.0), 0.0).result == NoteResult::Applied);
    CHECK(q.size() == 1);
    CHECK(anchor_mm(1234.5678) == 1234568);
    CHECK(anchor_mm(0.0005) == 1);
    CHECK(anchor_mm(-0.0004) == 0);
}

TEST_CASE("notes: with a full queue, correct sends the first to the end and evicts nothing") {
    NoteQueue q;
    q.reset(2000.0);
    for (int i = 0; i < kMaxNotes; ++i) {
        q.apply(corner(static_cast<double>(i) * 7.0, NoteGrade::G3, NoteSide::Left), 0.0);
    }
    REQUIRE(q.size() == kMaxNotes);
    const std::uint32_t second_id = q.at(1).id;
    const NoteApplied a = q.apply(correct_order(0.0, NoteGrade::G5, NoteSide::Right), 0.0);
    CHECK(a.result == NoteResult::Applied);
    CHECK(a.erased == 0);
    CHECK(q.erased_total() == 0);
    CHECK(q.size() == kMaxNotes);
    CHECK(q.at(0).id == second_id);
    CHECK(q.last().id == a.note.id);
    // La siguiente curva echa a la que ahora es primera por llegada: la segunda de antes.
    const NoteApplied b = q.apply(corner(1900.0, NoteGrade::G1, NoteSide::Left), 0.0);
    CHECK(b.erased == 1);
    CHECK(q.erased(0).id == second_id);
    // «Borrar esta» con la cola llena: quita esa y nada más.
    const NoteApplied c = q.apply(erase_this_order(7.0 * 100.0), 0.0);
    CHECK(c.result == NoteResult::Applied);
    CHECK(c.erased == 1);
    CHECK(q.size() == kMaxNotes - 1);
}

TEST_CASE("notes: two passes with the same orders leave the same queue") {
    auto run = [] {
        rally::sim::Pcg32 rng(404, 8);
        NoteQueue q;
        q.reset(1500.0);
        for (int i = 0; i < 2000; ++i) {
            std::vector<Note> notes;
            for (int k = 0; k < q.size(); ++k) {
                notes.push_back(q.at(k));
            }
            const NoteOrder o = ref_order(rng, 1500.0, notes, true);
            q.apply(o, static_cast<double>(rng.next_u32() % 1500));
        }
        std::vector<Note> out;
        for (int k = 0; k < q.size(); ++k) {
            out.push_back(q.at(k));
        }
        return std::make_pair(out, q.erased_total());
    };
    const auto a = run();
    const auto b = run();
    CHECK(a.first == b.first);
    CHECK(a.second == b.second);
    CHECK_FALSE(a.first.empty());
}

// ---- Modificador y distancia sobre una nota ya pasada (lote 11, N2) ----

namespace {

std::vector<Note> snapshot(const NoteQueue& q) {
    std::vector<Note> v;
    for (int i = 0; i < q.size(); ++i) {
        v.push_back(q.at(i));
    }
    return v;
}

// Una orden rechazada no cambia ninguna nota ni cuenta borradas.
void check_untouched(const NoteQueue& q, const std::vector<Note>& before, std::uint32_t erased) {
    REQUIRE(q.size() == static_cast<int>(before.size()));
    for (int i = 0; i < q.size(); ++i) {
        CHECK(q.at(i) == before[static_cast<std::size_t>(i)]);
    }
    CHECK(q.erased_total() == erased);
}

} // namespace

TEST_CASE("notes: mark and distance on a passed note are refused and change nothing") {
    for (const bool use_mark : {true, false}) {
        INFO("orden: ", use_mark ? "modificador" : "distancia");
        const NoteOrder order =
            use_mark ? mark_order(NoteMark::Tightens) : distance_order(counter_distance(50));
        NoteQueue q = three_notes(); // 100, 200, 300; la última con «larga» y 80
        const std::vector<Note> before = snapshot(q);
        // Coche en el ancla: se aplica. Un milímetro más allá: ya pasada.
        NoteApplied a = q.apply(order, 300.0);
        CHECK(a.result == NoteResult::Applied);
        q = three_notes();
        const std::uint32_t revision = q.revision();
        a = q.apply(order, 300.001);
        CHECK(a.result == NoteResult::Passed);
        REQUIRE(a.has_note);
        CHECK(a.note == before.back()); // la nota destino, tal como está
        CHECK_FALSE(a.has_old);
        CHECK(a.erased == 0);
        check_untouched(q, before, 0);
        CHECK(q.last_result() == NoteResult::Passed);
        CHECK(q.revision() == revision + 1); // la revisión sube: la tablet recibe el aviso
        // Coche recolocado por detrás del ancla: vuelve a aplicarse.
        a = q.apply(order, 50.0);
        CHECK(a.result == NoteResult::Applied);
        CHECK_FALSE(q.at(2) == before.back());
    }
}

TEST_CASE("notes: mark and distance keep the order Invalid, NoNote, Passed") {
    NoteQueue q;
    q.reset(1000.0);
    CHECK(q.apply(mark_order(NoteMark::Opens), 900.0).result == NoteResult::NoNote);
    CHECK(q.apply(distance_order(counter_distance(50)), 900.0).result == NoteResult::NoNote);
    q.apply(corner(100.0, NoteGrade::G3, NoteSide::Left), 0.0);
    NoteOrder bad = distance_order(counter_distance(50));
    bad.distance.metres = 995; // fuera de rango
    CHECK(q.apply(bad, 900.0).result == NoteResult::Invalid);
    CHECK(q.apply(mark_order(NoteMark::Opens), 900.0).result == NoteResult::Passed);
}

TEST_CASE("notes: a lone hazard that is passed also refuses a mark") {
    NoteQueue q;
    q.reset(1000.0);
    q.apply(hazard_order(400.0, NoteMark::Crest), 0.0);
    const std::vector<Note> before = snapshot(q);
    // El dial de peligros manda mark_order: sobre un peligro ya pasado, «ya pasada».
    CHECK(q.apply(mark_order(NoteMark::Bumps), 450.0).result == NoteResult::Passed);
    check_untouched(q, before, 0);
    CHECK(q.apply(mark_order(NoteMark::Bumps), 399.0).result == NoteResult::Applied);
}

TEST_CASE("notes: after erase the new last note may be passed and then refuses a mark") {
    NoteQueue q = three_notes();
    q.apply(corner(250.0, NoteGrade::G2, NoteSide::Right), 0.0); // la última, por delante
    CHECK(q.apply(erase_last_order(), 400.0).result == NoteResult::Applied);
    const std::vector<Note> before = snapshot(q);
    CHECK(q.apply(mark_order(NoteMark::Opens), 400.0).result == NoteResult::Passed);
    check_untouched(q, before, 1);
    // Con «borrar esta» de la última, igual.
    q = three_notes();
    CHECK(q.apply(erase_this_order(300.0), 400.0).result == NoteResult::Applied);
    CHECK(q.apply(distance_order(counter_distance(50)), 400.0).result == NoteResult::Passed);
}

// Datos de `grabaciones/20261216-113201-notas.csv` (sesión de Lucas del 2026-12-16, tramo Sierra),
// pasos 9505 a 24246: cada fila con su `car_s`. El CSV solo da el texto de la nota, no el
// modificador pedido: donde la fila no cambia el texto se usa uno que la nota no tiene
// (Tightens), y en 17498 y 17522 Opens (la única marca que había).
TEST_CASE("notes: the 113201 log replays with ya pasada where the car was past the note") {
    struct Row {
        int step;
        NoteOrder order;
        double car_s;
        NoteResult result;
        std::uint32_t id;       // id de la nota de la fila; 0 = vaciar
        const char* note_after; // texto de la nota destino tras la orden
    };
    const NoteResult ok = NoteResult::Applied;
    const NoteResult passed = NoteResult::Passed;
    const Row rows[] = {
        {9505, corner(242.356, NoteGrade::G3, NoteSide::Left), 197.769, ok, 1, "3 izquierda"},
        {9748, corner(382.887, NoteGrade::G3, NoteSide::Left), 205.818, ok, 2, "3 izquierda"},
        {15899, mark_order(NoteMark::Opens), 603.305, passed, 2, "3 izquierda"},
        {17102, distance_order(counter_distance(50)), 758.030, passed, 2, "3 izquierda"},
        {17498, mark_order(NoteMark::Opens), 805.333, passed, 2, "3 izquierda"},
        {17522, mark_order(NoteMark::Opens), 807.968, passed, 2, "3 izquierda"},
        {18008, mark_order(NoteMark::Long), 855.319, passed, 2, "3 izquierda"},
        {18672, corner(995.483, NoteGrade::G2, NoteSide::Left), 919.348, ok, 3, "2 izquierda"},
        {18924, mark_order(NoteMark::Long), 940.208, ok, 3, "2 izquierda larga"},
        {19272, mark_order(NoteMark::Opens), 968.965, ok, 3, "2 izquierda se abre larga"},
        {20019, mark_order(NoteMark::Tightens), 1025.269, passed, 3, "2 izquierda se abre larga"},
        {20319, mark_order(NoteMark::Tightens), 1051.567, passed, 3, "2 izquierda se abre larga"},
        {20583, corner(1140.990, NoteGrade::G4, NoteSide::Right), 1071.821, ok, 4, "4 derecha"},
        {21815, mark_order(NoteMark::Long), 1143.005, passed, 4, "4 derecha"},
        {21935, distance_order(counter_distance(50)), 1150.787, passed, 4, "4 derecha"},
        {21975, erase_last_order(), 1152.927, ok, 4, "4 derecha"},
        // El fallo N2: la última pasa a ser la 3, ya pasada.
        {22979, mark_order(NoteMark::Tightens), 1186.672, passed, 3, "2 izquierda se abre larga"},
        // Añadida: no está en el registro; comprueba la distancia sobre la nota 3 ya pasada.
        {22980, distance_order(counter_distance(50)), 1186.672, passed, 3,
         "2 izquierda se abre larga"},
        {23098, corner(1263.255, NoteGrade::G4, NoteSide::Right), 1190.707, ok, 5, "4 derecha"},
        {23526, clear_all_order(), 1196.996, ok, 0, ""},
        {24246, corner(1263.255, NoteGrade::G3, NoteSide::Left), 1195.913, ok, 6, "3 izquierda"},
    };
    NoteQueue q;
    q.reset(2000.0);
    for (const Row& r : rows) {
        INFO("paso ", r.step);
        const std::vector<Note> before = snapshot(q);
        const std::uint32_t erased = q.erased_total();
        const NoteApplied a = q.apply(r.order, r.car_s);
        CHECK(a.result == r.result);
        CHECK(q.last_result() == r.result);
        if (r.id != 0) {
            REQUIRE(a.has_note);
            CHECK(a.note.id == r.id);
            CHECK(note_call_text(a.note) == r.note_after);
        }
        if (r.result == passed) {
            check_untouched(q, before, erased);
            CHECK(a.erased == 0);
            CHECK_FALSE(a.has_old);
        }
    }
    // Al final: solo queda la nota 6; se borraron 1 (borrar) + 4 (vaciar: 1, 2, 3 y 5).
    REQUIRE(q.size() == 1);
    CHECK(q.at(0).id == 6);
    CHECK(q.at(0).s == doctest::Approx(1263.255));
    REQUIRE(q.erased_total() == 5);
    CHECK(q.erased(0).id == 4);
    CHECK(note_call_text(q.erased(0)) == "4 derecha");
    CHECK(note_call_text(q.erased(1)) == "3 izquierda");
    CHECK(note_call_text(q.erased(2)) == "3 izquierda");
    CHECK(note_call_text(q.erased(3)) == "2 izquierda se abre larga");
    CHECK(q.erased(4).id == 5);
}
