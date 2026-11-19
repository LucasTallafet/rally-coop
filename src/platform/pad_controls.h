#pragma once

#include "platform/keys.h"

#include <array>
#include <cstdint>
#include <span>

namespace rally::platform {

// El mando por posición, en código puro (sin raylib ni SDL): qué entradas físicas son cada
// PadControl y qué botones acaban de pulsarse. gamepad.cpp lee TODOS los botones y los ejes (esta
// es la única lista de lo que se lee; comprueba con static_assert que los índices son los de SDL);
// el conductor y el copiloto reparten esa lectura por su tabla de teclas.

// Índices de SDL_GamepadButton y de SDL_GamepadAxis.
inline constexpr int kPadButtonCount = 26;
inline constexpr int kPadAxisCount = 6;
enum PadButtonId : int {
    kPadSouth = 0,
    kPadEast = 1,
    kPadWest = 2,
    kPadNorth = 3,
    kPadBack = 4,
    kPadGuide = 5,
    kPadStart = 6,
    kPadLeftStick = 7,
    kPadRightStick = 8,
    kPadLeftShoulder = 9,
    kPadRightShoulder = 10,
    kPadDpadUp = 11,
    kPadDpadDown = 12,
    kPadDpadLeft = 13,
    kPadDpadRight = 14,
};
enum PadAxisId : int {
    kAxisLeftX = 0,
    kAxisLeftY = 1,
    kAxisRightX = 2,
    kAxisRightY = 3,
    kAxisLeftTrigger = 4,
    kAxisRightTrigger = 5,
};

// Entradas físicas de un control: bit i = botón i; bit 32 + j = eje j.
std::uint64_t pad_inputs(PadControl control);
// Solo los botones (la máscara de 32 bits de PadState::buttons).
std::uint32_t pad_buttons(PadControl control);
// Las dos mitades de un control en pareja (arriba/abajo, izquierdo/derecho); un control suelto
// tiene todo en `first`.
struct PadPair {
    std::uint32_t first = 0;
    std::uint32_t second = 0;
};
PadPair pad_pair(PadControl control);
// Índice del eje de un control de un solo eje (-1 si no lo es) y del botón de un control de un
// solo botón (-1 si no lo es).
int pad_axis_index(PadControl control);
int pad_button_index(PadControl control);

// ¿Acaba de pulsarse el botón de la acción? (`pressed`: los botones con flanco de esta lectura).
// Solo para las acciones sin pareja (Pausa, Cámara, Cámara del copiloto, Orientación y Cursor por
// defecto): con filas en pareja la fila entera valdría para las dos acciones.
bool pad_pressed(ActionRef action, std::uint8_t context, std::uint32_t pressed,
                 std::span<const KeyBinding> table = key_table());

} // namespace rally::platform
