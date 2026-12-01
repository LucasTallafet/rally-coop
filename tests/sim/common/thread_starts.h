#pragma once

#include <cstdint>

// Hilos que arrancan en el proceso de rally_tests_sim (tarea sim-menores, lote 9).
//
// El contador de tests/common/new_counter.cpp cuenta las llamadas al operator new de todos los
// hilos. Ningún test de este ejecutable lanza hilos, pero Windows sí puede arrancarlos en el
// proceso (los del cargador o los del grupo de hilos de ntdll), y cada hilo nuevo pasa por la
// inicialización de las variables thread_local del ejecutable: las de doctest (sus ostringstream y
// su vector de INFO) reservan con nuestro operator new. Si un hilo arranca mientras un test mide
// sus reservas, esas reservas se suman a las del test sin ser suyas.
//
// thread_starts.cpp registra dos retrollamadas TLS del ejecutable, una antes y otra después de la
// inicialización de los thread_local de cada hilo nuevo: `begun` cuenta las primeras y `done` las
// segundas (done ≤ begun).
namespace rally::tests {

struct ThreadStarts {
    std::uint64_t begun = 0; // hilos que han empezado su inicialización TLS
    std::uint64_t done = 0;  // hilos que la han terminado
};

ThreadStarts thread_starts();

// Una ventana de medida, abierta con `open` (leído antes del contador de reservas) y cerrada con
// `close` (leído después): ningún hilo estaba a medias de su inicialización al abrirla ni empezó
// una dentro. Entonces las reservas de la ventana son todas del hilo que mide.
inline bool no_thread_started(const ThreadStarts& open, const ThreadStarts& close) {
    return open.done == close.begun;
}

} // namespace rally::tests
