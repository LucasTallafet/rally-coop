#pragma once

#include <cstdint>
#include <string>

namespace rally::platform {

// Las líneas de red de F3 en el juego que conduce (lote 10). Puras para medir su ancho en el peor
// caso (tests/platform/test_screen_layout.cpp): el panel se ajusta a las muestras de
// screen_layout.cpp, que no las incluyen, y una línea más ancha se recorta.

// «red: escucha en todas las interfaces, puerto 29470» (con --abierto, también sin copiloto).
std::string host_listen_line(std::uint16_t port);
// «red: copiloto remoto   estados enviados 123».
std::string host_link_line(bool local, std::uint64_t sent);
// «red: RTT 1.2 ms (variación 0.3 ms)». La variación de ENet es una desviación media suavizada,
// no σ; el RTT incluye hasta un fotograma de cada lado y con la red simulada (Z) no cambia.
std::string host_rtt_line(double rtt_ms, double variance_ms);

} // namespace rally::platform
