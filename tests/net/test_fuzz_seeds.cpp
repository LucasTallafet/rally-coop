// Semillas del fuzzing de la red (lote 11, fuzz-juego): mensajes que salen de los codificadores
// reales, guardados en tests/net/fuzz/corpus. Cada valid_<decodificador>_* se decodifica y cada
// crash_<decodificador>_* (reproductor de una caída arreglada) se rechaza. El generador solo
// escribe con RALLY_WRITE_FUZZ_NET_CORPUS=<carpeta>.

#include "car_worlds.h"
#include "fuzz_net_one.h"
#include "game/notes.h"
#include "io/atomic_file.h"
#include "io/recording.h"
#include "net/car_state.h"
#include "net/notes_wire.h"
#include "net/protocol.h"
#include "net/tablet_wire.h"

#include <doctest/doctest.h>

#include <array>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size);

namespace {

using namespace rally::net;
using namespace rally::game;
namespace fs = std::filesystem;

std::span<const std::uint8_t> bytes_of(const std::string& s) {
    return {reinterpret_cast<const std::uint8_t*>(s.data()), s.size()};
}

constexpr std::array<std::string_view, 8> kDecoders = {"car_state",    "hello",       "reply",
                                                       "world",        "note_order",  "notes_state",
                                                       "tablet_order", "tablet_state"};

// "valid_world_full.bin" -> "world"; "" si el nombre no sigue el patrón.
std::string_view decoder_of(std::string_view name, std::string_view prefix) {
    if (!name.starts_with(prefix)) {
        return {};
    }
    name.remove_prefix(prefix.size());
    for (const std::string_view decoder : kDecoders) {
        if (name.starts_with(decoder) && name.size() > decoder.size() &&
            name[decoder.size()] == '_') {
            return decoder;
        }
    }
    return {};
}

std::string read_all(const fs::path& path) {
    std::string bytes;
    std::string error;
    REQUIRE_MESSAGE(rally::io::read_file(path.string(), bytes, error), error);
    return bytes;
}

void write_seed(const fs::path& dir, const std::string& name, const std::string& bytes) {
    std::string error;
    REQUIRE_MESSAGE(rally::io::write_file_atomic(dir / name, bytes, error), error);
}

} // namespace

// Genera las semillas una vez; sin la variable no hace nada.
TEST_CASE("fuzz_seeds_net: write the seeds when RALLY_WRITE_FUZZ_NET_CORPUS is set") {
    char* path = nullptr;
    std::size_t path_size = 0;
    if (_dupenv_s(&path, &path_size, "RALLY_WRITE_FUZZ_NET_CORPUS") != 0 || path == nullptr) {
        MESSAGE("RALLY_WRITE_FUZZ_NET_CORPUS sin definir: no se generan las semillas");
        return;
    }
    const fs::path dir = path;
    std::free(path);
    fs::create_directories(dir);

    {
        rally::net::CarState s;
        s.generation = 3;
        s.step = 480;
        s.x = 12.5;
        s.y = 1.2;
        s.z = -30.0;
        s.gear = 3;
        s.rpm = 5200;
        s.s = 120.0;
        s.on_road = true;
        std::array<std::uint8_t, kCarStateBytes> wire{};
        encode(s, wire);
        write_seed(dir, "valid_car_state_driving.bin",
                   std::string(reinterpret_cast<const char*>(wire.data()), wire.size()));
    }
    write_seed(dir, "valid_hello_v6.bin", encode_hello(kProtocolVersion));
    {
        Reply accepted;
        accepted.accepted = true;
        write_seed(dir, "valid_reply_accepted.bin", encode_reply(accepted));
        Reply rejected;
        rejected.accepted = false;
        rejected.reason = "versión del protocolo distinta";
        write_seed(dir, "valid_reply_rejected_reason.bin", encode_reply(rejected));
    }
    {
        WorldInfo empty;
        empty.generation = 1;
        write_seed(dir, "valid_world_empty_texts.bin", encode_world(empty));
        WorldInfo full;
        full.generation = 2;
        full.zone_hash = 0x1122334455667788ull;
        full.stage_ground_hash = 0x99AABBCCDDEEFF00ull;
        full.world_bytes = std::string(64, '\x05');
        full.car_text = "name = test\nmass = 1100\n";
        write_seed(dir, "valid_world_full_texts.bin", encode_world(full));
        // El mundo de verdad de lazadas (la descripción de la cabecera del .rrec del tramo): el
        // mensaje más grande de la red, de más de 8 KiB (el límite de -max_len por defecto de
        // libFuzzer es 4096).
        const rally::io::ParseResult stage = rally::io::parse(
            read_all(fs::path(RALLY_IO_FUZZ_CORPUS_DIR) / "valid_stage_lazadas.rrec"));
        REQUIRE(stage.ok);
        WorldInfo lazadas;
        lazadas.generation = 2;
        lazadas.zone_hash = 0x1122334455667788ull;
        lazadas.stage_ground_hash = stage.recording.header.stage_ground_hash;
        lazadas.world_bytes = stage.recording.header.world;
        lazadas.car_text = rally::tests::reference_car_text();
        write_seed(dir, "valid_world_lazadas.bin", encode_world(lazadas));
    }
    {
        const NoteOrder orders[] = {corner_order(123.4, NoteGrade::G4, NoteSide::Left),
                                    hazard_order(77.7, NoteMark::Jump),
                                    mark_order(NoteMark::Long),
                                    distance_order(counter_distance(120)),
                                    erase_last_order(),
                                    clear_all_order(),
                                    correct_order(123.4, NoteGrade::G2, NoteSide::Right),
                                    erase_this_order(88.8)};
        const char* names[] = {"corner",     "hazard",    "mark",    "distance",
                               "erase_last", "clear_all", "correct", "erase_this"};
        for (int i = 0; i < 8; ++i) {
            write_seed(dir, std::string("valid_note_order_") + names[i] + ".bin",
                       encode_note_order(orders[i], 2));
        }
    }
    {
        NoteQueue empty;
        empty.reset(3000.0);
        write_seed(dir, "valid_notes_state_0_notes.bin",
                   encode_notes_state(notes_state_from(empty, 1)));
        NoteQueue few;
        few.reset(3000.0);
        few.apply(corner_order(100.0, NoteGrade::G3, NoteSide::Left), 0.0);
        few.apply(mark_order(NoteMark::Tightens), 0.0);
        few.apply(distance_order(counter_distance(50)), 0.0);
        few.apply(hazard_order(300.0, NoteMark::Crest), 0.0);
        write_seed(dir, "valid_notes_state_few_notes.bin",
                   encode_notes_state(notes_state_from(few, 1)));
        NoteQueue full;
        full.reset(3000.0);
        for (int i = 0; i < kMaxNotes; ++i) {
            full.apply(corner_order(i, NoteGrade::G3, NoteSide::Left), 0.0);
        }
        write_seed(dir, "valid_notes_state_256_notes.bin",
                   encode_notes_state(notes_state_from(full, 1)));
    }
    write_seed(dir, "valid_tablet_order_gen4.bin", encode_tablet_order(4));
    {
        TabletState idle;
        idle.generation = 2;
        write_seed(dir, "valid_tablet_state_idle.bin", encode_tablet_state(idle));
        TabletState active;
        active.generation = 2;
        active.orders = 3;
        active.last_kind = EventKind::Cancel;
        active.last_result = Reject::NothingToCancel;
        active.stowed = true;
        active.active = true;
        active.action = 1;
        active.phase = Phase::Execute;
        active.start = 100;
        active.end = 292;
        write_seed(dir, "valid_tablet_state_active.bin", encode_tablet_state(active));
    }
}

TEST_CASE("fuzz_seeds_net: every valid seed decodes and every crash seed is rejected") {
    const fs::path dir = RALLY_NET_FUZZ_CORPUS_DIR;
    REQUIRE(fs::is_directory(dir));
    int valid = 0;
    int crashes = 0;
    std::vector<std::string> decoders_seen;
    for (const auto& entry : fs::directory_iterator(dir)) {
        const std::string name = entry.path().filename().string();
        const std::string bytes = read_all(entry.path());
        CAPTURE(name);
        if (const std::string_view decoder = decoder_of(name, "valid_"); !decoder.empty()) {
            CHECK(fuzz::decode_as(decoder, bytes_of(bytes)));
            ++valid;
            decoders_seen.emplace_back(decoder);
        } else if (const std::string_view crash = decoder_of(name, "crash_"); !crash.empty()) {
            CHECK_FALSE(fuzz::decode_as(crash, bytes_of(bytes)));
            ++crashes;
        }
        // Cada mensaje lleva su byte de tipo: solo lo acepta su decodificador.
        // Entra por el mismo punto de entrada que libFuzzer (fuzz_net_messages.cpp): si estuviera
        // vacío, last_result() se quedaría en -1.
        fuzz::clear_last_result();
        CHECK(LLVMFuzzerTestOneInput(reinterpret_cast<const std::uint8_t*>(bytes.data()),
                                     bytes.size()) == 0);
        const int accepted = fuzz::last_result();
        if (name.starts_with("valid_")) {
            CHECK(accepted == 1);
        } else if (name.starts_with("crash_")) {
            CHECK(accepted == 0);
        }
        if (name == "valid_notes_state_256_notes.bin") {
            CHECK(bytes.size() == 26 + 8 * static_cast<std::size_t>(kMaxNotes));
        }
        if (name == "valid_world_lazadas.bin") {
            CHECK(bytes.size() > 8192);
        }
        if (name == "valid_car_state_driving.bin") {
            CHECK(bytes.size() == kCarStateBytes);
        }
    }
    CHECK(valid >= 20);
    // Todos los decodificadores tienen al menos una semilla válida.
    for (const std::string_view decoder : kDecoders) {
        bool found = false;
        for (const std::string& seen : decoders_seen) {
            found = found || seen == decoder;
        }
        CHECK_MESSAGE(found, std::string(decoder));
    }
    MESSAGE("semillas válidas: " << valid << ", reproductores de caídas: " << crashes);
}
