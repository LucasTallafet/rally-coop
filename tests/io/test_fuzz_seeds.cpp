// Semillas del fuzzing del .rrec (lote 11, fuzz-juego): copias de tests/data/recordings en
// tests/io/fuzz/corpus (valid_*) y reproductores de las caídas arregladas (crash_*). Las copias
// se quedan con la kSimVersion con que se copiaron: aquí solo se comprueba que se leen, nunca su
// hash, sus pasos ni su tiempo.

#include "fuzz_rrec_one.h"
#include "io/recording.h"

#include <doctest/doctest.h>

#include <filesystem>
#include <string>

namespace fs = std::filesystem;

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size);

TEST_CASE("fuzz_seeds_rrec: every valid seed is read and every crash seed is rejected") {
    const fs::path dir = RALLY_IO_FUZZ_CORPUS_DIR;
    REQUIRE(fs::is_directory(dir));
    int valid = 0;
    int crashes = 0;
    bool has_stage = false;
    for (const auto& entry : fs::directory_iterator(dir)) {
        const std::string name = entry.path().filename().string();
        std::string bytes;
        std::string error;
        REQUIRE_MESSAGE(rally::io::read_file(entry.path().string(), bytes, error), error);
        CAPTURE(name);
        // Entra por el mismo punto de entrada que libFuzzer (fuzz_rrec.cpp): si estuviera vacío,
        // last_result() se quedaría en -1.
        rally::io::fuzz::clear_last_result();
        CHECK(LLVMFuzzerTestOneInput(reinterpret_cast<const std::uint8_t*>(bytes.data()),
                                     bytes.size()) == 0);
        const int result = rally::io::fuzz::last_result();
        CHECK((result == 0 || result == 1));
        const bool accepted = result == 1;
        if (name.starts_with("valid_")) {
            CHECK(accepted);
            ++valid;
            const rally::io::ParseResult parsed = rally::io::parse(bytes);
            has_stage = has_stage || (parsed.ok && parsed.recording.header.format_version == 8);
        } else if (name.starts_with("crash_")) {
            CHECK_FALSE(accepted);
            ++crashes;
        }
    }
    CHECK(valid >= 4);
    CHECK(has_stage);
    MESSAGE("semillas válidas: " << valid << ", reproductores de caídas: " << crashes);
}
