#include "platform/copilot_keys.h"

#include "platform/demo_camera_keys.h"
#include "platform/demo_screen_keys.h"
#include "platform/window_keys.h"

#include <vector>

namespace rally::platform {

namespace {

constexpr std::uint8_t a(CopilotAction action) { return static_cast<std::uint8_t>(action); }

constexpr KeyBinding kRows[] = {
    {a(CopilotAction::SimulatedNet),
     {chord(Key::Z), {}},
     kNoAction,
     {},
     PadControl::None,
     kContextCopilot,
     KeyBlock::Debug,
     40,
     "Red simulada: no / media / mala",
     "solo en la ventana del copiloto (rally.exe --copiloto): media son 100 ± 30 ms con un 5 % de "
     "pérdida y mala, 250 ± 80 ms con un 20 %; solo afecta a los estados que recibe"},
    {a(CopilotAction::MapOrientation),
     {chord(Key::O), {}},
     kNoAction,
     {},
     PadControl::FaceEast,
     kContextCopilot,
     KeyBlock::Tablet,
     10,
     "Orientación del mapa: carretera / hacia delante",
     "solo en la ventana del copiloto: carretera orienta el mapa por la tangente del eje (no "
     "depende del morro ni de la velocidad); hacia delante, por la dirección del coche al punto "
     "del eje 40 m por delante (en las horquillas el mapa no da media vuelta)"},
    {a(CopilotAction::CursorNext),
     {chord(Key::Up), {}},
     a(CopilotAction::CursorPrevious),
     {chord(Key::Down), {}},
     PadControl::DPadVertical,
     kContextCopilot,
     KeyBlock::Tablet,
     20,
     "Cursor: siguiente / anterior cambio de dirección",
     "solo en la ventana del copiloto: salta al cambio de dirección siguiente o al anterior, nunca "
     "por detrás del coche, también a las curvas que ya tienen nota; mantenida más de 0,3 s, "
     "desliza por la carretera de 20 a 200 m/s en "
     "2 s; por defecto el cursor está en el siguiente cambio de dirección por delante del coche"},
    {a(CopilotAction::Camera),
     {chord(Key::Tab), {}},
     kNoAction,
     {},
     PadControl::RightStickPress,
     kContextCopilot,
     KeyBlock::CameraSeat,
     11,
     "Cámara del copiloto: asiento / persecución / toda la zona",
     "solo en la ventana del copiloto (la del conductor es Tab o Back): por turnos; en el tramo, "
     "también la fija"},
    {a(CopilotAction::CursorDefault),
     {chord(Key::Home), {}},
     kNoAction,
     {},
     PadControl::LeftStickPress,
     kContextCopilot,
     KeyBlock::Tablet,
     21,
     "Cursor: al valor por defecto",
     "solo en la ventana del copiloto: el cursor vuelve al siguiente cambio de dirección sin nota "
     "por delante del coche; con un dial abierto no hace nada"},
    {a(CopilotAction::TabletToggle),
     {chord(Key::T), {}},
     kNoAction,
     {},
     PadControl::FaceNorth,
     kContextCopilot,
     KeyBlock::Tablet,
     25,
     "Tablet: guardar / sacar",
     "solo en la ventana del copiloto: guarda la tablet (0,8 s) o la saca si está guardada; otra "
     "pulsación durante la acción la cancela. Con la tablet guardada no hay mapa ni diales: solo "
     "el anillo de la acción"},
    {a(CopilotAction::Pointer),
     {chord(Key::Space), {}},
     kNoAction,
     {},
     PadControl::None,
     kContextCopilot,
     KeyBlock::Tablet,
     30,
     "Puntero: mantener y pulsar en el mapa",
     "solo en la ventana del copiloto: mientras se mantiene, el ratón deja de mirar (se suelta el "
     "cursor y la cabeza se queda quieta) y un clic en la carretera del mapa coloca el cursor en "
     "el punto más cercano del eje; al soltar, el ratón vuelve a mirar desde donde estaba la "
     "cabeza"},
    {a(CopilotAction::DialLeft),
     {chord(Key::Left), {}},
     a(CopilotAction::DialRight),
     {chord(Key::Right), {}},
     PadControl::Shoulders,
     kContextCopilot,
     KeyBlock::Tablet,
     40,
     "Dial principal: mantener el lado y elegir la nota",
     "solo en la ventana del copiloto: la curva a la izquierda (Izquierda o LB/L1/L) o a la "
     "derecha "
     "(Derecha o RB/R1/R); "
     "con el teclado se elige con 1-6 o 7 para la horquilla (la última pulsada), con el mando con "
     "el stick izquierdo "
     "(6 arriba, H abajo; el centro cancela) y con el ratón manteniendo el botón sobre la rueda; "
     "al soltar se canta la nota en el cursor; sobre una curva con nota, la corrige"},
    {a(CopilotAction::DialSecondary),
     {chord(Key::S), {}},
     kNoAction,
     {},
     PadControl::RightTrigger,
     kContextCopilot,
     KeyBlock::Tablet,
     41,
     "Dial secundario: mantener y elegir",
     "solo en la ventana del copiloto: se cierra, se abre y larga; con el teclado, S mantenida y "
     "1-3 en ese orden; con el mando, el gatillo derecho (RT/R2/ZR) y el stick izquierdo; con el "
     "ratón, el "
     "botón izquierdo sobre la rueda secundaria; al soltar se canta. Siempre van a la última nota"},
    {a(CopilotAction::DialHazard),
     {chord(Key::P), {}},
     kNoAction,
     {},
     PadControl::FaceSouth,
     kContextCopilot,
     KeyBlock::Tablet,
     42,
     "Dial de peligros: mantener y elegir",
     "solo en la ventana del copiloto: cresta, salto, cuidado, no cortes, baches, piedras, se "
     "estrecha y contraperalte; con el teclado, P mantenida y 1-8 en ese orden; con el mando, el "
     "botón de abajo (A/Cruz/B) mantenido y el stick izquierdo; con el ratón, el botón izquierdo "
     "sobre la rueda "
     "de peligros; al soltar se canta (el centro cancela). Van a la última nota si el cursor no se "
     "ha movido a mano desde que se envió; si no, solos en el cursor"},
    {a(CopilotAction::DialDistance),
     {chord(Key::D), {}},
     kNoAction,
     {},
     PadControl::LeftTrigger,
     kContextCopilot,
     KeyBlock::Tablet,
     43,
     "Distancia: mantener y contar",
     "solo en la ventana del copiloto: la distancia después de la última nota, con el contador: "
     "parte de 50 m y cambia de 10 en 10, de 0 a 990; 0 se canta «y» (teclado: D mantenida y "
     "Izquierda y Derecha; mando: gatillo izquierdo (LT/L2/ZL) y cruceta izquierda y derecha; "
     "ratón: los "
     "botones [-], [cantar] y [+]); al soltar se canta, aunque no se haya tocado nada (50 m). "
     "Nunca se rellena con la distancia real"},
    {a(CopilotAction::Erase),
     {chord(Key::Backspace), {}},
     kNoAction,
     {},
     PadControl::FaceWest,
     kContextCopilot,
     KeyBlock::Tablet,
     44,
     "Borrar: la nota del cursor o la última / todas",
     "solo en la ventana del copiloto: una pulsación borra la nota del cursor si está sobre una "
     "curva con nota, o la última nota enviada; mantenida 1 s "
     "vacía todas las notas, también las que el coche ya ha pasado. Con el ratón, el botón "
     "«borrar»"},
    {a(CopilotAction::Pick1),
     {chord(Key::One), {}},
     a(CopilotAction::Pick2),
     {chord(Key::Two), {}},
     PadControl::None,
     kContextCopilot,
     KeyBlock::Tablet,
     50,
     "Elegir 1 / 2",
     "solo en la ventana del copiloto, con un dial mantenido: la nota 1 o 2 del dial principal; la "
     "opción 1 o 2 del secundario o de la rueda de distancias"},
    {a(CopilotAction::Pick3),
     {chord(Key::Three), {}},
     a(CopilotAction::Pick4),
     {chord(Key::Four), {}},
     PadControl::None,
     kContextCopilot,
     KeyBlock::Tablet,
     51,
     "Elegir 3 / 4",
     "solo en la ventana del copiloto, con un dial mantenido: la nota 3 o 4; la opción 3 o 4"},
    {a(CopilotAction::Pick5),
     {chord(Key::Five), {}},
     a(CopilotAction::Pick6),
     {chord(Key::Six), {}},
     PadControl::None,
     kContextCopilot,
     KeyBlock::Tablet,
     52,
     "Elegir 5 / 6",
     "solo en la ventana del copiloto, con un dial mantenido: la nota 5 o 6; la opción 5 o 6"},
    {a(CopilotAction::Pick7),
     {chord(Key::Seven), {}},
     a(CopilotAction::Pick8),
     {chord(Key::Eight), {}},
     PadControl::None,
     kContextCopilot,
     KeyBlock::Tablet,
     53,
     "Elegir 7 / 8",
     "solo en la ventana del copiloto: con los peligros mantenidos, la opción 7 u 8; con el lado "
     "del dial principal mantenido, el 7 elige la horquilla (H) y el 8 "
     "no "
     "hace nada"},
};

bool same_action(const KeyBinding& b, ActionRef ref) {
    return b.table == ref.table && b.action == ref.index;
}

std::vector<KeyBinding> make_help_table() {
    const ActionRef wanted[] = {action(CopilotAction::Camera),
                                action(ScreenAction::DebugPanel),
                                action(ScreenAction::Perf),
                                action(ScreenAction::Help),
                                action(WindowAction::Fullscreen),
                                action(WindowAction::Exit),
                                action(CopilotAction::SimulatedNet),
                                action(CameraAction::Look),
                                action(CopilotAction::MapOrientation),
                                action(CopilotAction::CursorNext),
                                action(CopilotAction::CursorDefault),
                                action(CopilotAction::TabletToggle),
                                action(CopilotAction::Pointer),
                                action(CopilotAction::DialLeft),
                                action(CopilotAction::DialSecondary),
                                action(CopilotAction::DialHazard),
                                action(CopilotAction::DialDistance),
                                action(CopilotAction::Erase),
                                action(CopilotAction::Pick1),
                                action(CopilotAction::Pick3),
                                action(CopilotAction::Pick5),
                                action(CopilotAction::Pick7)};
    std::vector<KeyBinding> rows;
    for (const KeyBinding& b : key_table()) {
        for (const ActionRef& ref : wanted) {
            if (same_action(b, ref)) {
                KeyBinding row = b;
                if (same_action(b, action(CopilotAction::Camera))) {
                    row.text = "Cámara: asiento / persecución / toda la zona";
                }
                if (same_action(b, action(CameraAction::Look))) {
                    row.text = "Mirar: stick o ratón (central: al frente)";
                }
                rows.push_back(row);
            }
        }
    }
    return rows;
}

} // namespace

const KeyTable kCopilotKeys{"copiloto", kRows, static_cast<std::uint8_t>(CopilotAction::Count)};

std::span<const KeyBinding> copilot_help_table() {
    static const std::vector<KeyBinding> rows = make_help_table();
    return rows;
}

SimulatedNet next_simulated_net(SimulatedNet level) {
    switch (level) {
    case SimulatedNet::Off:
        return SimulatedNet::Medium;
    case SimulatedNet::Medium:
        return SimulatedNet::Bad;
    case SimulatedNet::Bad:
        break;
    }
    return SimulatedNet::Off;
}

std::string_view simulated_net_name(SimulatedNet level) {
    switch (level) {
    case SimulatedNet::Off:
        return "no";
    case SimulatedNet::Medium:
        return "media (100 ± 30 ms, 5 %)";
    case SimulatedNet::Bad:
        return "mala (250 ± 80 ms, 20 %)";
    }
    return "";
}

net::Impairment simulated_net_params(SimulatedNet level) {
    switch (level) {
    case SimulatedNet::Off:
        return {0.0, 0.0, 0.0};
    case SimulatedNet::Medium:
        return {0.100, 0.030, 0.05};
    case SimulatedNet::Bad:
        return {0.250, 0.080, 0.20};
    }
    return {};
}

} // namespace rally::platform
