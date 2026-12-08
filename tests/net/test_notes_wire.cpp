// Mensajes de notas del protocolo 6: ida y vuelta y rechazo de lo mal formado. Sin ENet.

#include "game/notes.h"
#include "net/notes_wire.h"
#include "net/protocol.h"
#include "net/wire.h"
#include "sim/pcg32.h"

#include <doctest/doctest.h>

#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace {

using namespace rally::net;
using namespace rally::game;

std::span<const std::uint8_t> bytes_of(const std::string& s) {
    return {reinterpret_cast<const std::uint8_t*>(s.data()), s.size()};
}

const NoteMark kHazards[8] = {NoteMark::Crest,   NoteMark::Jump,         NoteMark::Caution,
                              NoteMark::DontCut, NoteMark::Bumps,        NoteMark::Rocks,
                              NoteMark::Narrows, NoteMark::AdverseCamber};

NoteOrder random_order(rally::sim::Pcg32& rng) {
    const std::uint32_t pick = rng.next_u32() % 100;
    const double s = static_cast<double>(rng.next_u32() % 3000000) / 1000.0;
    if (pick < 50) {
        return corner_order(s, static_cast<NoteGrade>(1 + rng.next_u32() % 7),
                            rng.next_u32() % 2 == 0 ? NoteSide::Left : NoteSide::Right);
    }
    if (pick < 58) {
        return hazard_order(s, kHazards[rng.next_u32() % 8]);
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

// La orden tal como llega: el ancla pasa por milímetros.
NoteOrder arrived(NoteOrder o) {
    if (o.kind == NoteOrderKind::Corner || o.kind == NoteOrderKind::Hazard ||
        o.kind == NoteOrderKind::CorrectNote || o.kind == NoteOrderKind::EraseThis) {
        o.s = from_mm(to_mm(o.s));
    }
    return o;
}

NoteQueue random_queue(rally::sim::Pcg32& rng, int orders) {
    NoteQueue q;
    q.reset(3000.0);
    for (int i = 0; i < orders; ++i) {
        NoteOrder o = random_order(rng);
        while (o.kind == NoteOrderKind::ClearAll || o.kind == NoteOrderKind::EraseLast) {
            o = random_order(rng);
        }
        q.apply(o, 1500.0);
    }
    return q;
}

} // namespace

TEST_CASE("net_notes_wire: every kind of order makes the round trip") {
    rally::sim::Pcg32 rng(3, 4);
    const NoteDistance far = counter_distance(990);
    const NoteOrder orders[] = {
        corner_order(123.4567, NoteGrade::Hairpin, NoteSide::Right),
        corner_order(0.0, NoteGrade::G1, NoteSide::Left),
        corner_order(-3.2, NoteGrade::G6, NoteSide::Left),
        hazard_order(77.7, NoteMark::Crest),
        hazard_order(88.0, NoteMark::Jump),
        hazard_order(99.0, NoteMark::Caution),
        mark_order(NoteMark::Tightens),
        mark_order(NoteMark::Caution),
        distance_order(far),
        distance_order(counter_distance(0)),
        distance_order(counter_distance(300)),
        erase_last_order(),
        clear_all_order(),
        correct_order(123.4567, NoteGrade::G4, NoteSide::Left),
        correct_order(0.0, NoteGrade::Hairpin, NoteSide::Right),
        erase_this_order(88.8888),
        erase_this_order(0.0),
    };
    for (const NoteOrder& o : orders) {
        const std::string msg = encode_note_order(o, 7);
        CHECK(msg.size() == kNoteOrderBytes);
        NoteOrder back;
        std::uint8_t generation = 0;
        REQUIRE(decode_note_order(bytes_of(msg), back, generation));
        CHECK(generation == 7);
        CHECK(back == arrived(o));
    }
    // Los 8 peligros, solos y como marca a la última nota, y los 3 modificadores.
    for (int m = 0; m < kNoteMarkCount; ++m) {
        const NoteMark mark = static_cast<NoteMark>(m);
        std::vector<NoteOrder> list;
        list.push_back(mark_order(mark));
        if (is_hazard(mark)) {
            list.push_back(hazard_order(55.5, mark));
        }
        for (const NoteOrder& o : list) {
            const std::string msg = encode_note_order(o, 1);
            CHECK(msg.size() == kNoteOrderBytes);
            NoteOrder back;
            std::uint8_t generation = 0;
            REQUIRE(decode_note_order(bytes_of(msg), back, generation));
            CHECK(back == arrived(o));
        }
    }
    // 200 órdenes al azar.
    for (int i = 0; i < 200; ++i) {
        const NoteOrder o = random_order(rng);
        NoteOrder back;
        std::uint8_t generation = 0;
        const std::string msg = encode_note_order(o, 255);
        REQUIRE(decode_note_order(bytes_of(msg), back, generation));
        CHECK(back == arrived(o));
        CHECK(generation == 255);
    }
}

TEST_CASE("net_notes_wire: the state of the notes makes the round trip with 0, 1 and 256 notes") {
    rally::sim::Pcg32 rng(9, 9);
    for (const int count : {0, 1, 40, kMaxNotes}) {
        NoteQueue q;
        q.reset(3000.0);
        for (int i = 0; i < count; ++i) {
            q.apply(corner_order(static_cast<double>(rng.next_u32() % 3000000) / 1000.0,
                                 static_cast<NoteGrade>(1 + rng.next_u32() % 7), NoteSide::Left),
                    0.0);
        }
        if (count > 0) {
            q.apply(mark_order(NoteMark::Long), 0.0);
            q.apply(mark_order(NoteMark::AdverseCamber), 0.0);
            q.apply(distance_order(counter_distance(120)), 0.0);
        }
        const NotesState state = notes_state_from(q, 3);
        CHECK(state.count == count);
        const std::string msg = encode_notes_state(state);
        CHECK(msg.size() == 26 + 8 * static_cast<std::size_t>(count));
        NotesState back;
        REQUIRE(decode_notes_state(bytes_of(msg), back));
        CHECK(back == state);
        CHECK(back.has_last == (count > 0));
        if (count > 0) {
            CHECK(back.last.marks ==
                  (mark_bit(NoteMark::Long) | mark_bit(NoteMark::AdverseCamber)));
            CHECK(back.last.distance.metres == 120);
            CHECK(back.last.distance.source == DistanceSource::Counter);
        }
        CHECK(back.revision == q.revision());
    }
    // 2074 B con 256 notas (26 + 8 por nota).
    NoteQueue q;
    q.reset(3000.0);
    for (int i = 0; i < kMaxNotes; ++i) {
        q.apply(corner_order(i, NoteGrade::G3, NoteSide::Left), 0.0);
    }
    CHECK(encode_notes_state(notes_state_from(q, 0)).size() == 2074);
}

TEST_CASE("net_notes_wire: pending notes and the anchors the host has") {
    NoteQueue q;
    q.reset(2000.0);
    q.apply(corner_order(100.0, NoteGrade::G3, NoteSide::Left), 0.0);
    q.apply(corner_order(390.0, NoteGrade::G2, NoteSide::Right), 0.0);
    q.apply(corner_order(520.0, NoteGrade::G4, NoteSide::Left), 0.0);
    const NotesState s = notes_state_from(q, 0);
    CHECK(notes_ahead(s, -5.0) == 3);
    CHECK(notes_ahead(s, 100.0) == 3);
    CHECK(notes_ahead(s, 101.0) == 2);
    CHECK(notes_ahead(s, 600.0) == 0);
    CHECK(notes_has_anchor_near(s, 390.0, kNoteAnchorStepM));
    CHECK(notes_has_anchor_near(s, 390.0004, kNoteAnchorStepM));
    CHECK_FALSE(notes_has_anchor_near(s, 391.0, kNoteAnchorStepM));
}

TEST_CASE("net_notes_wire: a lone hazard stays in the anchors, quantized to the millimetre") {
    NoteQueue q;
    q.reset(2000.0);
    q.apply(hazard_order(123.4567, NoteMark::Rocks), 0.0);
    const NotesState s = notes_state_from(q, 0);
    REQUIRE(s.count == 1);
    CHECK(s.anchors[0] == from_mm(to_mm(123.4567)));
    CHECK(notes_has_anchor_near(s, 123.4567, kNoteAnchorStepM));
    CHECK(s.last.marks == mark_bit(NoteMark::Rocks));
    NotesState back;
    const std::string msg = encode_notes_state(s);
    REQUIRE(decode_notes_state(bytes_of(msg), back));
    CHECK(back.anchors[0] == s.anchors[0]);
}

TEST_CASE("net_notes_wire: malformed orders are rejected") {
    const std::string good =
        encode_note_order(corner_order(10.0, NoteGrade::G3, NoteSide::Left), 1);
    NoteOrder o;
    std::uint8_t g = 0;
    REQUIRE(decode_note_order(bytes_of(good), o, g));
    // Todos los tamaños de 0 a 40 B menos el bueno, cortando y alargando.
    for (std::size_t n = 0; n <= 40; ++n) {
        if (n == kNoteOrderBytes) {
            continue;
        }
        std::string msg = good;
        msg.resize(n, '\0');
        CHECK_FALSE(decode_note_order(bytes_of(msg), o, g));
    }
    auto with = [&](std::size_t index, std::uint8_t value) {
        std::string msg = good;
        msg[index] = static_cast<char>(value);
        return msg;
    };
    // Layout: 0 tipo, 1 generación, 2 clase, 3..6 s, 7 grado, 8 lado, 9 marca, 10 clase de
    // distancia, 11..12 metros, 13 forma.
    CHECK_FALSE(decode_note_order(bytes_of(with(0, 99)), o, g));             // tipo desconocido
    CHECK_FALSE(decode_note_order(bytes_of(with(0, kMsgNotesState)), o, g)); // tipo de otro mensaje
    CHECK_FALSE(decode_note_order(bytes_of(with(2, 0)), o, g));              // clase 0
    CHECK_FALSE(decode_note_order(bytes_of(with(2, 9)), o, g));              // clase 9
    CHECK_FALSE(decode_note_order(bytes_of(with(7, 8)), o, g));              // grado fuera de rango
    CHECK_FALSE(decode_note_order(bytes_of(with(7, 0)), o, g));              // curva sin grado
    CHECK_FALSE(decode_note_order(bytes_of(with(8, 3)), o, g));              // lado fuera de rango
    CHECK_FALSE(decode_note_order(bytes_of(with(8, 0)), o, g));              // curva sin lado
    CHECK_FALSE(decode_note_order(bytes_of(with(9, 11)), o, g));             // marca fuera de rango
    CHECK_FALSE(decode_note_order(bytes_of(with(9, 1)), o, g));              // campo sin usar
    CHECK_FALSE(decode_note_order(bytes_of(with(10, 1)), o, g));             // distancia sin usar
    CHECK_FALSE(decode_note_order(bytes_of(with(13, 1)), o, g));             // forma sin usar
    // Metros fuera de rango y formas incoherentes en una orden de distancia.
    NoteDistance bad = counter_distance(10);
    std::string d = encode_note_order(distance_order(bad), 1);
    d[11] = static_cast<char>(0xDF); // 991 = 0x03DF
    d[12] = 0x03;
    CHECK_FALSE(decode_note_order(bytes_of(d), o, g));
    d = encode_note_order(distance_order(counter_distance(80)), 1);
    d[13] = 0; // metros con forma None
    CHECK_FALSE(decode_note_order(bytes_of(d), o, g));
    d = encode_note_order(distance_order(counter_distance(80)), 1);
    d[11] = 85; // no es múltiplo de 10
    CHECK_FALSE(decode_note_order(bytes_of(d), o, g));
    d = encode_note_order(distance_order(counter_distance(0)), 1);
    d[11] = 5; // «y» con metros que no son múltiplo de 10
    CHECK_FALSE(decode_note_order(bytes_of(d), o, g));
    d = encode_note_order(distance_order(counter_distance(80)), 1);
    d[10] = 2; // la clase «300+» ya no existe
    CHECK_FALSE(decode_note_order(bytes_of(d), o, g));
    d = encode_note_order(distance_order(counter_distance(80)), 1);
    d[13] = 3; // forma desconocida
    CHECK_FALSE(decode_note_order(bytes_of(d), o, g));
    // Una orden de borrar con un campo de más.
    std::string e = encode_note_order(erase_last_order(), 1);
    REQUIRE(decode_note_order(bytes_of(e), o, g));
    e[4] = 1;
    CHECK_FALSE(decode_note_order(bytes_of(e), o, g));
    // Un peligro con una marca que no es un peligro: los tres modificadores.
    for (const NoteMark modifier : {NoteMark::Long, NoteMark::Tightens, NoteMark::Opens}) {
        std::string h = encode_note_order(hazard_order(5.0, NoteMark::Crest), 1);
        h[9] = static_cast<char>(modifier);
        CHECK_FALSE(decode_note_order(bytes_of(h), o, g));
    }
    // «No cortes» ya es un peligro: viaja solo.
    std::string h = encode_note_order(hazard_order(5.0, NoteMark::Crest), 1);
    h[9] = static_cast<char>(NoteMark::DontCut);
    CHECK(decode_note_order(bytes_of(h), o, g));
}

TEST_CASE("net_notes_wire: malformed states are rejected") {
    rally::sim::Pcg32 rng(2, 2);
    const NoteQueue q = random_queue(rng, 30);
    REQUIRE(q.size() > 3);
    const std::string good = encode_notes_state(notes_state_from(q, 1));
    NotesState s;
    REQUIRE(decode_notes_state(bytes_of(good), s));
    for (std::size_t n = 0; n < good.size(); ++n) { // cortado en cualquier punto
        CHECK_FALSE(decode_notes_state(bytes_of(good.substr(0, n)), s));
    }
    CHECK_FALSE(decode_notes_state(bytes_of(good + std::string(1, '\0')), s));
    auto with = [&](std::size_t index, std::uint8_t value) {
        std::string msg = good;
        msg[index] = static_cast<char>(value);
        return msg;
    };
    // Layout: 0 tipo, 1 generación, 2..5 revisión, 6 resultado, 7 hay última, 8..23 nota (id, s,
    // grado 16, lado 17, marcas 18..19, distancia 20..22, forma 23), 24..25 n.
    CHECK_FALSE(decode_notes_state(bytes_of(with(0, kMsgNoteOrder)), s));
    CHECK_FALSE(decode_notes_state(bytes_of(with(6, 4)), s));  // resultado fuera de rango
    CHECK_FALSE(decode_notes_state(bytes_of(with(7, 2)), s));  // «hay última» no es 0 ni 1
    CHECK_FALSE(decode_notes_state(bytes_of(with(7, 0)), s));  // sin última pero con notas
    CHECK_FALSE(decode_notes_state(bytes_of(with(16, 9)), s)); // grado de la última fuera de rango
    CHECK_FALSE(decode_notes_state(bytes_of(with(17, 3)), s)); // lado fuera de rango
    CHECK_FALSE(decode_notes_state(bytes_of(with(19, 0x08)), s)); // marca reservada (bit 11)
    CHECK_FALSE(decode_notes_state(bytes_of(with(19, 0x80)), s)); // marca reservada (bit 15)
    CHECK_FALSE(decode_notes_state(bytes_of(with(20, 2)), s));    // clase de distancia 300+
    CHECK_FALSE(decode_notes_state(bytes_of(with(24, 5)), s));    // n que no cuadra con el tamaño
    std::string many = good;
    many[25] = 2; // n = 0x0200 = 512 > 256
    many.resize(26 + 8 * 512, '\0');
    CHECK_FALSE(decode_notes_state(bytes_of(many), s));
}

TEST_CASE("net_notes_wire: 10000 random messages are rejected or come back identical") {
    rally::sim::Pcg32 rng(2026, 11);
    rally::sim::Pcg32 queue_rng(1, 1);
    const std::string order = encode_note_order(random_order(queue_rng), 5);
    const std::string state = encode_notes_state(notes_state_from(random_queue(queue_rng, 20), 5));
    int accepted_orders = 0;
    int accepted_states = 0;
    for (int i = 0; i < 10000; ++i) {
        std::string msg;
        if (i % 2 == 0) { // bytes al azar, con el tipo bueno la mitad de las veces
            msg.resize(rng.next_u32() % 1101);
            for (char& c : msg) {
                c = static_cast<char>(rng.next_u32() & 0xFF);
            }
            if (!msg.empty() && rng.next_u32() % 2 == 0) {
                msg[0] =
                    static_cast<char>(rng.next_u32() % 2 == 0 ? kMsgNoteOrder : kMsgNotesState);
            }
        } else { // un mensaje bueno con un byte cambiado
            msg = rng.next_u32() % 2 == 0 ? order : state;
            msg[rng.next_u32() % msg.size()] = static_cast<char>(rng.next_u32() & 0xFF);
        }
        NoteOrder o;
        std::uint8_t g = 0;
        if (decode_note_order(bytes_of(msg), o, g)) {
            ++accepted_orders;
            CHECK(encode_note_order(o, g) == msg);
        }
        NotesState s;
        if (decode_notes_state(bytes_of(msg), s)) {
            ++accepted_states;
            CHECK(encode_notes_state(s) == msg);
        }
    }
    MESSAGE("aceptados: ", accepted_orders, " órdenes y ", accepted_states, " estados");
}

TEST_CASE("net_notes_wire: the two new orders keep their fields and reject the unused ones") {
    NoteOrder o;
    std::uint8_t g = 0;
    // Layout como arriba: 2 clase, 3..6 s, 7 grado, 8 lado, 9 marca, 10 clase de distancia.
    const std::string c = encode_note_order(correct_order(10.0, NoteGrade::G3, NoteSide::Left), 1);
    REQUIRE(decode_note_order(bytes_of(c), o, g));
    CHECK(o.kind == NoteOrderKind::CorrectNote);
    CHECK(c[2] == 7);
    CHECK_FALSE(decode_note_order(bytes_of([&] {
                                      std::string m = c;
                                      m[7] = 0;
                                      return m;
                                  }()),
                                  o, g));
    CHECK_FALSE(decode_note_order(bytes_of([&] {
                                      std::string m = c;
                                      m[8] = 0;
                                      return m;
                                  }()),
                                  o, g));
    CHECK_FALSE(decode_note_order(bytes_of([&] {
                                      std::string m = c;
                                      m[9] = 1;
                                      return m;
                                  }()),
                                  o, g));
    CHECK_FALSE(decode_note_order(bytes_of([&] {
                                      std::string m = c;
                                      m[10] = 1;
                                      return m;
                                  }()),
                                  o, g));
    const std::string e = encode_note_order(erase_this_order(10.0), 1);
    REQUIRE(decode_note_order(bytes_of(e), o, g));
    CHECK(o.kind == NoteOrderKind::EraseThis);
    CHECK(e[2] == 8);
    CHECK(o.s == 10.0);
    CHECK_FALSE(decode_note_order(bytes_of([&] {
                                      std::string m = e;
                                      m[7] = 1;
                                      return m;
                                  }()),
                                  o, g));
    CHECK_FALSE(decode_note_order(bytes_of([&] {
                                      std::string m = e;
                                      m[8] = 1;
                                      return m;
                                  }()),
                                  o, g));
    CHECK_FALSE(decode_note_order(bytes_of([&] {
                                      std::string m = e;
                                      m[9] = 1;
                                      return m;
                                  }()),
                                  o, g));
    CHECK_FALSE(decode_note_order(bytes_of([&] {
                                      std::string m = e;
                                      m[2] = 9;
                                      return m;
                                  }()),
                                  o, g));
    // «Borrar la última» y «vaciar» siguen sin ancla.
    std::string last = encode_note_order(erase_last_order(), 1);
    last[3] = 1;
    CHECK_FALSE(decode_note_order(bytes_of(last), o, g));
}

TEST_CASE("net_notes_wire: the state carries the content of every note") {
    NoteQueue q;
    q.reset(3000.0);
    q.apply(corner_order(100.0, NoteGrade::G3, NoteSide::Left), 0.0);
    q.apply(mark_order(NoteMark::Tightens), 0.0);
    q.apply(distance_order(counter_distance(990)), 0.0);
    q.apply(hazard_order(250.5, NoteMark::AdverseCamber), 0.0);
    q.apply(distance_order(counter_distance(0)), 0.0);
    q.apply(corner_order(400.0, NoteGrade::Hairpin, NoteSide::Right), 0.0);
    const NotesState s = notes_state_from(q, 4);
    REQUIRE(s.count == 3);
    CHECK(s.notes[0].grade == NoteGrade::G3);
    CHECK(s.notes[0].side == NoteSide::Left);
    CHECK(s.notes[0].marks == mark_bit(NoteMark::Tightens));
    CHECK(s.notes[0].distance.metres == 990);
    CHECK(s.notes[1].grade == NoteGrade::None);
    CHECK(s.notes[1].marks == mark_bit(NoteMark::AdverseCamber));
    CHECK(s.notes[1].distance.kind == DistanceKind::Metres);
    CHECK(s.notes[1].distance.metres == 0);
    CHECK(s.notes[2].grade == NoteGrade::Hairpin);
    for (int i = 0; i < 3; ++i) {
        CHECK(s.notes[static_cast<std::size_t>(i)].id == 0);
        CHECK(s.notes[static_cast<std::size_t>(i)].s == s.anchors[static_cast<std::size_t>(i)]);
    }
    // La última de la cola es la última nota, salvo el id.
    Note same = s.notes[2];
    same.id = s.last.id;
    CHECK(same == s.last);
    NotesState back;
    const std::string msg = encode_notes_state(s);
    REQUIRE(decode_notes_state(bytes_of(msg), back));
    CHECK(back == s);
    // Nada pasado de la cuenta: las posiciones de las notas son las de las anclas.
    CHECK(notes_ahead(back, 300.0) == 1);
}

TEST_CASE("net_notes_wire: a note of the state is rejected field by field") {
    NoteQueue q;
    q.reset(3000.0);
    q.apply(corner_order(100.0, NoteGrade::G3, NoteSide::Left), 0.0);
    q.apply(distance_order(counter_distance(80)), 0.0);
    const std::string good = encode_notes_state(notes_state_from(q, 1));
    REQUIRE(good.size() == 26 + 8);
    NotesState s;
    REQUIRE(decode_notes_state(bytes_of(good), s));
    // Layout de la nota 0: 26..29 ancla, 30 grado (bits 0..3) y lado (4..5), 31..32 marcas,
    // 33 distancia (0 ninguna, 1 + metros/10).
    auto with = [&](std::size_t index, std::uint8_t value) {
        std::string msg = good;
        msg[index] = static_cast<char>(value);
        return msg;
    };
    CHECK(static_cast<std::uint8_t>(good[30]) == (3 | (1 << 4)));
    CHECK(static_cast<std::uint8_t>(good[33]) == 9);
    for (unsigned grade = 8; grade <= 15; ++grade) {
        CHECK_FALSE(
            decode_notes_state(bytes_of(with(30, static_cast<std::uint8_t>(grade | 0x10))), s));
    }
    CHECK_FALSE(decode_notes_state(bytes_of(with(30, 3 | (3 << 4))), s)); // lado 3
    CHECK_FALSE(decode_notes_state(bytes_of(with(30, 3 | 0x40)), s));     // bit 6
    CHECK_FALSE(decode_notes_state(bytes_of(with(30, 3 | 0x80)), s));     // bit 7
    CHECK_FALSE(decode_notes_state(bytes_of(with(30, 3)), s));            // grado sin lado
    CHECK_FALSE(decode_notes_state(bytes_of(with(30, 0x10)), s));         // lado sin grado
    CHECK_FALSE(decode_notes_state(bytes_of(with(30, 0)), s));            // nota vacía
    CHECK_FALSE(decode_notes_state(bytes_of(with(32, 0x08)), s));         // marca bit 11
    CHECK_FALSE(decode_notes_state(bytes_of(with(32, 0x80)), s));         // marca bit 15
    CHECK_FALSE(decode_notes_state(bytes_of(with(33, 101)), s));          // distancia > 990 m
    CHECK_FALSE(decode_notes_state(bytes_of(with(33, 255)), s));
    CHECK(decode_notes_state(bytes_of(with(33, 100)), s)); // 990 m
    CHECK(decode_notes_state(bytes_of(with(33, 0)), s));   // sin distancia
}

TEST_CASE("net_notes_wire: game anchor_mm gives what the wire does") {
    for (const double x : {0.0, 0.0005, 0.0015, -0.0004, -0.0005, 123.4567, 1234.5678, -7.25, 1e7,
                           -1e7, 1e12, -1e12}) {
        CHECK(rally::game::anchor_mm(x) == to_mm(x));
    }
}

TEST_CASE("net_notes_wire: a state with the result already passed makes the round trip") {
    NoteQueue q;
    q.reset(1000.0);
    q.apply(corner_order(100.0, NoteGrade::G3, NoteSide::Left), 0.0);
    q.apply(correct_order(100.0, NoteGrade::G2, NoteSide::Right), 500.0);
    const NotesState s = notes_state_from(q, 2);
    CHECK(s.last_result == NoteResult::Passed);
    NotesState back;
    const std::string msg = encode_notes_state(s);
    REQUIRE(decode_notes_state(bytes_of(msg), back));
    CHECK(back.last_result == NoteResult::Passed);
    CHECK(back == s);
}
