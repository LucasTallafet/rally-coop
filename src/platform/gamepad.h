#pragma once

#include "platform/input_shaping.h"
#include "platform/pad_roles.h"

#include <cstdint>
#include <string>

namespace rally::platform {

// Mandos del conductor. raylib (backend SDL3) los abre y los cierra al conectar y
// desconectar; aquí se leen directamente con SDL3, para que ejes, botón de salto, vibración,
// nombre y tipo salgan siempre del mismo mando (GetGamepadName de raylib busca en una lista
// que, tras reconectar mandos, deja de coincidir con sus huecos).
// Botones por posición, nunca por letra: freno de mano = el de abajo de la cara derecha
// (A en Xbox, ✕ en PlayStation, B en Nintendo), recolocar = el de arriba (Y, △, X), bajar
// marcha = hombro izquierdo y subir = hombro derecho. Gatillo derecho = acelerador e
// izquierdo = freno.
//
// Dos papeles en un PC (lote 9): con el conductor y el copiloto abiertos a la vez, cada proceso lee
// solo el mando de su papel (platform/pad_roles) y su aviso de SDL deja leerlo sin el foco. Con un
// solo papel, todos los mandos y el «último usado», como siempre.
class Gamepads {
public:
    // El papel de este proceso y --mando <n> (0 = sin elegir). Una vez, al empezar.
    void set_role(PadRole role, int manual) {
        role_ = role;
        manual_ = manual;
    }
    // Si en este fotograma hay dos papeles (pad_roles: two_roles_driver / two_roles_copilot). Con
    // dos, el mando de cada papel se lee aunque la ventana no tenga el foco (aviso de SDL).
    void set_shared(bool two_roles);
    bool shared() const { return shared_; }

    // Lee los mandos conectados y devuelve el estado del activo (PadTracker).
    // La dirección del stick va con la sensibilidad dada (en %; 100 = la curva de siempre).
    PadState read(int steer_sensitivity_pct = kSteerSensitivityDefaultPct);

    // Vibra el mando activo (nada si no hay o si la duración es 0).
    void rumble(const Rumble& rumble);

    int connected() const { return connected_; }
    // Posición (1..n, la que enseña el overlay) del mando de este papel; 0 si no lo hay o si manda
    // el «último usado» (un solo papel sin --mando).
    int position() const { return position_; }
    // true una vez cuando el mando asignado cambia (llega, se pierde o es otro) con dos papeles o
    // con --mando; `text` lleva «mando N: nombre (tipo)» o «sin mando asignado».
    bool take_assignment_news(std::string& text);
    // Del mando activo: nombre (SDL_GetGamepadName) y tipo (SDL_GetGamepadStringForType);
    // nullptr si no hay mando activo.
    const char* active_name() const;
    const char* active_type() const;
    bool active_throttle_digital() const { return tracker_.right_trigger_digital(shown_id()); }
    bool active_brake_digital() const { return tracker_.left_trigger_digital(shown_id()); }

private:
    // El mando que enseñan el nombre, el tipo y la vibración: el asignado, o el último usado.
    std::uint32_t shown_id() const;

    PadTracker tracker_;
    int connected_ = 0;
    PadRole role_ = PadRole::Driver;
    int manual_ = 0;
    bool shared_ = false;
    int hint_ = -1; // el aviso de SDL puesto: -1 sin poner, 0 apagado, 1 encendido
    int position_ = 0;
    std::uint32_t assigned_id_ = 0; // con Mode::One, su mando; si no, 0
    bool news_ = false;
};

} // namespace rally::platform
