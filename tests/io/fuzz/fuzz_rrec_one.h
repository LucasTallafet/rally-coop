#pragma once

// Lo que hace el juego con una grabación que llega de fuera (lote 11, fuzz-juego): io::parse y,
// si sale bien, io::parse_world con la descripción del mundo de la cabecera. La usan el objetivo
// de libFuzzer (fuzz_rrec), el pasador del corpus de los presets normales (fuzz_corpus_rrec) y el
// test de las semillas.

#include <cstddef>
#include <cstdint>
#include <string_view>

namespace rally::io::fuzz {

// Devuelve true si parse y parse_world aceptan los bytes. No debe abortar ni leer fuera de
// `data` con ninguna entrada.
// Resultado de la ultima fuzz_rrec_one (1 acepta, 0 rechaza, -1 si no se ha llamado desde
// clear_last_result): el test de las semillas lo usa para comprobar que LLVMFuzzerTestOneInput de
// verdad la llama.
int last_result();
void clear_last_result();

bool fuzz_rrec_one(const std::uint8_t* data, std::size_t size);
bool fuzz_rrec_one(std::string_view bytes);

} // namespace rally::io::fuzz
