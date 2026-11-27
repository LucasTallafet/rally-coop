#pragma once

#include "platform/button_latch.h"
#include "platform/cursor_capture.h"
#include "platform/gamepad.h"
#include "platform/head_look.h"
#include "platform/mouse_steer.h"
#include "platform/reset_hold.h"
#include "sim/sim_input.h"

namespace rally::platform {

// Entrada del conductor: teclado y mando activo, mezclados por eje (gana el de mayor
// magnitud; combine_inputs). Se lee una vez por fotograma y se aplica igual a todos sus
// pasos; solo enteros llegan a la simulación, que suaviza la dirección y el acelerador
// digital por paso (sim/input_smoothing.h).
// Teclas y botones del mando: la tabla de platform/keys (bloque Conducir).
class DriverInput {
public:
    // step_count: pasos de física de este fotograma. Los botones de pulsación de los
    // fotogramas sin pasos se guardan para el siguiente que los tenga (ButtonLatch).
    // paused: la demo está en pausa (recolocar mantenido no cuenta; ResetHold).
    sim::SimInput read(int step_count, bool paused = false);
    // Recolocar mantenido (lote 8): el anillo.
    const ResetHold& reset_hold() const { return reset_hold_; }
    // Los botones del mando pulsados en la última lectura, con la ventana con el foco o siempre con
    // dos papeles (la pausa y la cámara; la demo los usa en el fotograma siguiente: handle_keys va
    // antes de read).
    std::uint32_t pad_pressed() const { return pad_pressed_; }
    Gamepads& gamepads() { return gamepads_; }
    const Gamepads& gamepads() const { return gamepads_; }

    // Dirección con ratón (tarea 2.5b), antes de read() en cada fotograma: si el jugador la ha
    // elegido, su sensibilidad y si se puede capturar el cursor ahora (no en pausa). Con el ratón
    // elegido, la ventana con el foco y la captura permitida, el cursor queda capturado y su
    // desplazamiento horizontal mueve el volante; al soltarlo (pausa, foco perdido, teclado), el
    // volante vuelve al centro. Al capturar se descarta el primer desplazamiento (el salto del
    // cursor). X o el botón central recentran. Con la dirección por teclado (F7), el cursor se
    // captura igual y el ratón mira (look()); con la dirección por ratón, el ratón es el volante y
    // no mira.
    void set_mouse(bool enabled, int full_lock_px, bool capture_allowed);
    // Mirar con la cabeza (lote 4), tras read(): el stick derecho (con la ventana con el foco
    // o siempre con dos papeles), el desplazamiento del ratón y el botón central. dt_s lo pone
    // quien llama.
    const HeadLookInput& look() const { return look_; }
    bool mouse_enabled() const { return mouse_enabled_; }
    bool mouse_captured() const { return cursor_.captured(); }
    const MouseSteer& mouse() const { return mouse_; }
    // Sensibilidad de la dirección del stick (tarea 2.8, en %), antes de read(). El ratón y el
    // teclado no la usan.
    void set_steer_sensitivity(int pct) { steer_sensitivity_pct_ = pct; }

private:
    void update_mouse();

    Gamepads gamepads_;
    ButtonLatch latch_;
    ResetHold reset_hold_;
    std::uint32_t pad_pressed_ = 0;
    MouseSteer mouse_;
    bool mouse_enabled_ = false;
    bool mouse_capture_allowed_ = false;
    CursorCapture cursor_;
    HeadLookInput look_;
    MouseUse last_use_ = MouseUse::None; // el último uso con el cursor capturado
    int mouse_full_lock_px_ = 400;
    int steer_sensitivity_pct_ = kSteerSensitivityDefaultPct;
};

} // namespace rally::platform
