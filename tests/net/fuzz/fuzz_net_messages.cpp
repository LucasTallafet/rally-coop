// Objetivo de libFuzzer: los decodificadores del protocolo 6 (lote 11, fuzz-juego). Solo se compila
// con el preset windows-fuzz.

#include "fuzz_net_one.h"

#include <cstddef>
#include <cstdint>

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
    rally::net::fuzz::fuzz_net_one(data, size);
    return 0;
}
