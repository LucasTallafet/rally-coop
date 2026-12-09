#pragma once

// Grabaciones de test guardadas en tests/data/recordings que regenera su conductor con
// RALLY_WRITE_TEST_RECORDINGS=1 (road_run, road_off, zone_lap y zone_lap_other_zone).
// manejo-1 (mensajes/lote-10/manejo-1-respuesta-2.md §1): se regeneran conservando el formato
// del archivo que sustituyen, porque tests/io (test_format7.cpp) las usa como muestras del
// formato 6. El conductor graba en el formato actual; aquí se pasa al de la guardada.

#include "io/recording.h"
#include "io/replay.h"
#include "sim/sim_world.h"

#include <doctest/doctest.h>

#include <cstdint>
#include <string>

namespace rally::tests {

// `recording` en el formato de la grabación guardada en `path`: la cabecera y el pie nuevos, con
// la versión del formato de la guardada y su descripción del mundo (serialize_world solo escribe
// el formato actual). Comprueba que la descripción guardada es el mismo mundo (leída con su
// formato y vuelta a escribir en el actual da los mismos bytes) y que lo que graba el conductor
// cabe en ese formato (sin acciones, sin tramo y sin hash del suelo antes de la 7 y la 8).
inline io::Recording in_stored_format(const io::Recording& recording, const char* path) {
    std::string bytes;
    std::string error;
    REQUIRE(io::read_file(path, bytes, error));
    const io::ParseResult stored = io::parse(bytes);
    REQUIRE(stored.ok);
    const std::uint32_t format = stored.recording.header.format_version;
    io::Recording out = recording;
    out.header.format_version = format;
    sim::WorldDesc desc;
    REQUIRE(io::parse_world(stored.recording.header.world, desc, error, format));
    CHECK(io::serialize_world(desc) == recording.header.world);
    out.header.world = stored.recording.header.world;
    if (format < 7) {
        CHECK(recording.header.actions_text.empty());
        CHECK(recording.events.empty());
        CHECK(recording.footer.actions_hash == 0);
    }
    if (format < 8) {
        CHECK(recording.header.stage_ground_hash == 0);
        CHECK(recording.footer.stage == io::StageResult{});
    }
    return out;
}

// Con RALLY_WRITE_TEST_RECORDINGS=1, escribe `recording` en `path` con el formato de la guardada
// y comprueba que, leída del archivo, se repite con el mismo hash final.
inline void write_in_stored_format(const io::Recording& recording, const char* path) {
    const io::Recording out = in_stored_format(recording, path);
    std::string error;
    REQUIRE(io::write_file(path, io::serialize(out), error));
    std::string bytes;
    REQUIRE(io::read_file(path, bytes, error));
    const io::ParseResult parsed = io::parse(bytes);
    REQUIRE(parsed.ok);
    CHECK(parsed.recording.header.format_version == out.header.format_version);
    const io::ReplayResult replayed = io::replay(parsed.recording);
    CHECK(replayed.ran);
    CHECK(replayed.hash_ok);
}

} // namespace rally::tests
