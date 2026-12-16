#pragma once

#include <cstdint>

namespace rally::sim {

// Versión de la simulación. Sube en 1 cada vez que un cambio intencionado altera el
// resultado de una simulación (y con ello la huella de tests/sim/test_sim_world.cpp). Va en la
// cabecera de las grabaciones: rally_replay no compara el hash final de una grabación de
// otra versión, porque no tiene por qué coincidir.
// Versiones: 1 (tarea 2.1, la caja controlada); 2 (tarea 2.4, el coche); 3 (tarea 2.5, el
// neumático); 4 (tarea 2.5b, ayuda de dirección y velocidades de las manos); 5 (tarea 2.6,
// motor, turbo, embrague, caja y diferenciales); 6 (irregularidad-b, lote 8: la parte B de la capa
// de irregularidad, que la rueda nota en los tramos con las líneas nuevas); 7 (marcha-atras,
// lote 8: N → R y, en automático, 1ª → N por debajo de 6 km/h en lugar de 2); 8 (marcha-atras-2,
// lote 9: N → R y, en automático, 1ª → N por debajo de 14 km/h en lugar de 6); 9 (manejo-1, lote
// 10: carcasa solo en adherencia, control sin corte contra la marcha, ayuda de dirección en 25–50
// km/h con alivio por guiñada y barras estabilizadoras con la rigidez del archivo); 10 (manejo-2,
// lote 11: el alivio por guiñada de la ayuda de dirección con ganancia 4 en lugar de 2).
inline constexpr std::uint32_t kSimVersion = 10;

} // namespace rally::sim
