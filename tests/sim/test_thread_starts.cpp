#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include "new_counter.h"
#include "thread_starts.h"

#include <doctest/doctest.h>

#include <cstdint>
#include <windows.h>

// El detector de hilos de common/thread_starts.h (tarea sim-menores, lote 9): la causa del fallo
// intermitente del test de reservas de stage_track (lote 8, en Debug, `CHECK( 4 == 0 )`).

namespace {

DWORD WINAPI do_nothing(LPVOID) { return 0; }

} // namespace

TEST_CASE("thread_starts: a thread started in the window is seen with the allocations it makes") {
    // Un hilo de Windows que no ejecuta nada nuestro: solo pasa por la inicialización TLS del
    // ejecutable. CreateThread no llama a nuestro operator new; lo que cuente el contador en la
    // ventana es de esa inicialización (los thread_local de doctest).
    const rally::tests::ThreadStarts open = rally::tests::thread_starts();
    const std::uint64_t before = rally::tests::global_new_count();
    HANDLE thread = CreateThread(nullptr, 0, do_nothing, nullptr, 0, nullptr);
    REQUIRE(thread != nullptr);
    CHECK(WaitForSingleObject(thread, 10'000) == WAIT_OBJECT_0);
    CloseHandle(thread);
    const std::uint64_t after = rally::tests::global_new_count();
    const rally::tests::ThreadStarts close = rally::tests::thread_starts();
    MESSAGE("un hilo nuevo: ", close.begun - open.begun, " arrancados, ", after - before,
            " reservas en la ventana");
    CHECK(after - before > 0);
    CHECK(close.begun >= open.begun + 1);
    CHECK(close.done >= open.done + 1);
    CHECK(close.done <= close.begun);
    CHECK_FALSE(rally::tests::no_thread_started(open, close));
}
