// Objetivo de libFuzzer: el lector del .rrec y la descripción del mundo (lote 11, fuzz-juego).
// Solo se compila con el preset windows-fuzz.

#include "fuzz_rrec_one.h"

#include <cstddef>
#include <cstdint>

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
    rally::io::fuzz::fuzz_rrec_one(data, size);
    return 0;
}
