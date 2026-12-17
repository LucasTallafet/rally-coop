#pragma once

// Lo que hace la red con unos bytes que llegan de fuera: pasarlos por cada decodificador del
// protocolo 6 (lote 11, fuzz-juego). La usan el objetivo de libFuzzer (fuzz_net_messages), el
// pasador del corpus de los presets normales (fuzz_corpus_net) y el test de las semillas.

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

namespace rally::net::fuzz {

// Pasa los bytes por todos los decodificadores, como el copiloto (respuesta, mundo, notas, tablet)
// y el host (orden de la tablet, orden de nota, hola), y por el estado del coche. Devuelve cuántos
// los aceptaron. No debe abortar ni leer fuera de `data` con ninguna entrada.
int fuzz_net_one(const std::uint8_t* data, std::size_t size);

// Un decodificador por su nombre: car_state, hello, reply, world, note_order, notes_state,
// tablet_order o tablet_state. false si lo rechaza o si el nombre no existe.
// Lo que devolvio la ultima fuzz_net_one (-1 si no se ha llamado desde clear_last_result): el test
// de las semillas lo usa para comprobar que LLVMFuzzerTestOneInput de verdad la llama.
int last_result();
void clear_last_result();

bool decode_as(std::string_view decoder, std::span<const std::uint8_t> bytes);

} // namespace rally::net::fuzz
