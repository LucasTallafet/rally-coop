#pragma once

#include <cstdint>
#include <string_view>

namespace rally::platform {

// Un mando para cada papel cuando el conductor y el copiloto corren en el mismo PC (lote 9). Todo
// lo de aquí es puro: sin SDL, sin raylib y sin estado, para medirlo en los tests sin ventana ni
// mando. Gamepads (platform/gamepad) le pasa los mandos que ve SDL.

enum class PadRole : std::uint8_t { Driver, Copilot };

// Un mando conectado tal como lo ve este proceso. Los id de SDL son de cada proceso; la ruta
// (SDL_GetGamepadPathForID: en XInput «XInput#<hueco>», en HIDAPI la ruta HID) es la misma en los
// dos. `path` vacío = SDL no la da.
struct PadCandidate {
    std::uint32_t id = 0;
    std::string_view path;
};

// El orden de los mandos: por ruta, con los que no tienen ruta al final, y a igualdad por id. Sin
// estado: con los mismos mandos, las dos ventanas lo calculan igual. Escribe en `order` los índices
// de `pads` de menor a mayor posición y devuelve `count`. `order` tiene sitio para `count`.
int order_pads(const PadCandidate* pads, int count, int* order);

// Qué mando(s) lee un papel.
struct PadPick {
    enum class Mode : std::uint8_t {
        All, // todos, y manda el último usado (un solo papel, como antes de esta tarea)
        One, // solo `index`
        None // ninguno
    };
    Mode mode = Mode::None;
    int index = -1;   // en `pads`, con One
    int position = 0; // 1..n en el orden (el número que enseña el overlay); 0 si no es One
};

// Con `manual` >= 1 (--mando <n>): el de la posición n en el orden, o ninguno si hay menos (en
// cualquier modo: es una elección expresa). Sin él y con un solo papel: todos. Con dos papeles: el
// conductor, el primero del orden; el copiloto, el segundo (con un solo mando, ninguno). Del
// tercero en adelante, sin uso.
PadPick pick_pad(const PadCandidate* pads, int count, PadRole role, bool two_roles, int manual);

// Si el mando de la posición `index` de la lista de candidatos pasa a PadTracker: con All, todos;
// con One, solo el elegido; con None, ninguno. Es el filtro de Gamepads::read.
constexpr bool pick_includes(const PadPick& pick, int index) {
    return pick.mode == PadPick::Mode::All ||
           (pick.mode == PadPick::Mode::One && pick.index == index);
}

// Si hay noticia al cambiar el mando asignado: `before` es el id asignado en el fotograma anterior
// (0 = ninguno) y `now_id` el de ahora con `now`. Hay noticia cuando llega, se pierde o pasa a ser
// otro con dos papeles o con --mando; no la hay al volver a un solo papel (Mode::All: manda el
// último usado) ni mientras sigue sin haberlo.
bool assignment_news(std::uint32_t before, const PadPick& now, std::uint32_t now_id);

// Si el mando del papel actúa en este fotograma: con dos papeles, siempre; con uno, solo con el
// foco de la ventana (como antes). El teclado y el ratón siguen siendo de la ventana con el foco.
constexpr bool pad_counts(bool two_roles, bool focused) { return two_roles || focused; }

// Cuándo hay dos papeles en este proceso: el otro papel está conectado y en este mismo PC. Una
// dirección del propio PC que no sea de bucle local (la de Tailscale con --abierto) cuenta como
// remota en los dos lados (net/address.h), y entonces cada ventana lee su mando solo con el foco.
// Conductor: `copilot_local` es Host::copilot_local(). Copiloto: `connected` es el resultado de
// connect (decidido una vez, no el estado de la conexión) y `server_local` Copilot::server_local()
// después de connect (con un connect fallido, un solo papel). La red simulada (Z) no cambia el
// reparto.
constexpr bool two_roles_driver(bool copilot_connected, bool copilot_local) {
    return copilot_connected && copilot_local;
}
constexpr bool two_roles_copilot(bool connected, bool server_local) {
    return connected && server_local;
}

} // namespace rally::platform
