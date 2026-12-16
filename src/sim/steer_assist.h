#pragma once

#include "sim/car_data.h"
#include "sim/drivetrain.h"
#include "sim/input_smoothing.h"

#include <array>
#include <cstdint>

namespace rally::sim {

// Ayuda de dirección (tarea 2.5b; docs/05-decisiones.md, «Dirección»): limita el ángulo de las
// ruedas delanteras al de máximo agarre de la superficie respecto a su velocidad. Solo recorta
// lo que pide el jugador: el aplicado tiene el signo de la entrada, nunca es mayor que ella y
// nunca cruza el 0. Sin estado: se calcula al principio de cada paso con el estado del coche.
//
// Ventana de cada lado del giro, sobre la rueda delantera exterior (la de la izquierda para
// girar a la derecha y al revés; si va sin carga, la interior):
//   borde = δ_vel + α_pico (derecha) o δ_vel − α_pico (izquierda), con δ_vel el ángulo de la
//   velocidad del cuerpo en esa rueda (ejes del coche, + derecha) y α_pico el de su superficie.
// El borde, pasado a unidades de eje con la inversa de Ackermann y acotado a [0, kAxisMax], es
// el tope del objetivo hacia ese lado. Entre kAssistStartSpeed y kAssistFullSpeed el tope se
// mezcla con el giro completo; por debajo, giro completo.
//
// Alivio dentro de la banda (manejo-1, lote 10; docs/05-decisiones.md, «Dirección»): si el coche
// ya gira hacia ese lado o lleva el freno de mano echado, la mezcla deja más giro. Por lado,
//   r = max(r_guiñada, freno de mano), con r_guiñada = clamp(G·guiñada·v/(μ_pico·g), 0, 1)
// (G = kAssistYawReliefGain: la guiñada hacia ese lado frente a 1/G de la que da el agarre,
// μ_pico·g/v), y la
// fracción de la mezcla t pasa a (1 − r)·t + r·t⁴: continua en t = 1, y con r = 1 a media banda
// deja un 6 % del recorte. Desde kAssistFullSpeed, la ventana de antes sin cambios.
//
// Contravolante: la trasera desliza (|δ_vel,tras| > α_pico,tras, con alguna trasera con carga)
// y la entrada va hacia el lado al que se va la trasera (signo de δ_vel,tras). Ese lado no
// recorta. En todos los demás casos (recta, giro con agarre, cambio de lado en una chicane)
// recortan los dos lados.
//
// Sin recorte: ayuda desactivada, por debajo de kAssistStartSpeed, marcha atrás puesta o
// velocidad hacia atrás, y las dos delanteras sin carga (en el aire).

// manejo-1 (lote 10): la banda pasa de 15–30 a 25–50 km/h (la horquilla de R 17 a 51 km/h sin
// ABS recortaba 0,38 de media; mensajes/lote-10/manejo-medida-respuesta.md, parte 3).
inline constexpr float kAssistStartSpeed = 25.0f / 3.6f; // m/s: desde aquí, mezcla
inline constexpr float kAssistFullSpeed = 50.0f / 3.6f;  // m/s: desde aquí, la ventana entera
// manejo-2 (lote 11): G pasa de 2 a 4, el alivio entero con la cuarta parte de la guiñada del
// agarre. En la horquilla de R 17 (rally_hairpin_measure, rejilla de 50 a 66 km/h con 2ª y 1ª,
// sin ABS), la mediana con la ayuda frente a sin ella pasa de 1,066 × de tiempo y 0,918 × de
// salida (peor gesto) a 0,932 × y 1,124 ×; prueba del lote 10: sin la ayuda Lucas salía mejor.
inline constexpr float kAssistYawReliefGain = 4.0f;

// Control de tracción (tarea 2.8; sim/car_controller.h): deslizamiento permitido de las
// motrices, kTractionLowLimit o kTractionHighLimit × κ pico.
enum class TractionControl : std::uint8_t { Off = 0, Low = 1, High = 2 };
// Dureza de la suspensión (tarea 2.8): multiplicadores de [settings] del .car; la media es la
// del archivo.
enum class SuspensionSetting : std::uint8_t { Soft = 0, Medium = 1, Hard = 2 };

// Ayudas y ajustes del jugador que cambian la simulación. Van en la descripción del mundo y en
// la grabación; cambiar una reconstruye el mundo. Los valores por defecto son los de los tests y
// las grabaciones antiguas, y con ellos la simulación es la de antes de la 2.8 bit a bit.
struct DriverAids {
    bool steer_assist = false;
    GearboxMode gearbox = GearboxMode::Automatic; // tarea 2.6
    bool abs = false;                             // tarea 2.8
    TractionControl traction = TractionControl::Off;
    SuspensionSetting suspension = SuspensionSetting::Medium;
    friend bool operator==(const DriverAids&, const DriverAids&) = default;
};

// Rueda delantera que decide un lado del giro.
struct SteerSide {
    bool loaded = false;    // con carga (si no, ese lado no tiene ventana)
    bool outer = true;      // la exterior del giro; false: la interior (la exterior en el aire)
    float vel_angle = 0.0f; // rad: δ_vel de esa rueda, + derecha
    float tan_alpha_peak = 0.0f; // de la superficie que pisa
    float mu_peak = 0.0f;        // μ pico de esa superficie (el alivio por guiñada)
};

// Estado del coche al principio del paso que usa la ayuda.
struct SteerAssistInput {
    float speed = 0.0f;               // m/s: |v| horizontal del centro del eje delantero
    float forward_speed = 0.0f;       // m/s: su componente hacia delante
    bool reverse = false;             // marcha atrás puesta
    std::array<SteerSide, 2> side{};  // 0: giro a la derecha (FL); 1: a la izquierda (FR)
    bool rear_loaded = false;         // alguna trasera con carga
    float rear_vel_angle = 0.0f;      // rad: δ_vel del centro del eje trasero, + derecha
    float rear_tan_alpha_peak = 0.0f; // el mayor de las traseras con carga
    float yaw_rate = 0.0f;            // rad/s: guiñada del cuerpo, + derecha
    float handbrake = 0.0f;           // freno de mano aplicado en [0, 1] (ControlState)
};

inline constexpr int kSteerRight = 0;
inline constexpr int kSteerLeft = 1;

// Contexto de la dirección del paso: velocidad para las velocidades de giro y topes.
SteerContext steer_context(const SteerAssistInput& in, const CarData& car, bool assist);

// Ángulo de la rueda (rad, ≥ 0) con la dirección en `axis` ∈ [0, 1]: la interior gira
// axis·max_steer; la exterior, la mezcla de ese ángulo con el de Ackermann puro.
float wheel_angle_for_axis(const CarData& car, float axis, bool outer);
// Su inversa: la dirección en [0, 1] que da `angle` en esa rueda (acotada a [0, 1]).
float axis_for_wheel_angle(const CarData& car, float angle, bool outer);

} // namespace rally::sim
