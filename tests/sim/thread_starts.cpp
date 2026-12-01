// Retrollamadas TLS que cuentan los hilos que arrancan en rally_tests_sim (common/thread_starts.h).
//
// La CRT de MSVC llama a las retrollamadas de las secciones .CRT$XLA a .CRT$XLZ en orden
// alfabético, y la suya, la que inicializa las variables thread_local (__dyn_tls_init), está en
// .CRT$XLC. La de .CRT$XLB corre antes y la de .CRT$XLY después, en el mismo hilo nuevo: entre las
// dos quedan todas las reservas de esa inicialización.

#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include "thread_starts.h"

#include <atomic>
#include <windows.h>

namespace {

std::atomic<std::uint64_t> g_begun{0};
std::atomic<std::uint64_t> g_done{0};

void NTAPI on_thread_begin(PVOID, DWORD reason, PVOID) {
    if (reason == DLL_THREAD_ATTACH) {
        g_begun.fetch_add(1, std::memory_order_seq_cst);
    }
}

void NTAPI on_thread_done(PVOID, DWORD reason, PVOID) {
    if (reason == DLL_THREAD_ATTACH) {
        g_done.fetch_add(1, std::memory_order_seq_cst);
    }
}

} // namespace

#pragma section(".CRT$XLB", long, read)
#pragma section(".CRT$XLY", long, read)
extern "C" __declspec(allocate(".CRT$XLB")) const PIMAGE_TLS_CALLBACK rally_tls_thread_begin =
    on_thread_begin;
extern "C" __declspec(allocate(".CRT$XLY")) const PIMAGE_TLS_CALLBACK rally_tls_thread_done =
    on_thread_done;
// Que el enlazador no las quite (nadie las nombra) y que el ejecutable tenga directorio TLS.
#pragma comment(linker, "/INCLUDE:_tls_used")
#pragma comment(linker, "/INCLUDE:rally_tls_thread_begin")
#pragma comment(linker, "/INCLUDE:rally_tls_thread_done")

namespace rally::tests {

ThreadStarts thread_starts() {
    // Por qué basta no_thread_started(open, close): una reserva del hilo T dentro de la ventana
    // (entre las dos lecturas del contador de reservas) va detrás del begun++ de T y delante de su
    // done++; entonces close.begun ≥ open.done + 1. Eso pide que la lectura del contador de
    // reservas no se mueva detrás de esta función ni la de antes delante: ese contador es relaxed
    // (tests/common/new_counter.cpp), y en x64 con MSVC las cargas no se reordenan entre sí y los
    // fetch_add (lock xadd) son barreras completas. La barrera de aquí lo deja escrito también
    // para el compilador.
    std::atomic_thread_fence(std::memory_order_seq_cst);
    ThreadStarts out;
    // done antes que begun: así done ≤ begun también en lo leído.
    out.done = g_done.load(std::memory_order_seq_cst);
    out.begun = g_begun.load(std::memory_order_seq_cst);
    std::atomic_thread_fence(std::memory_order_seq_cst);
    return out;
}

} // namespace rally::tests
