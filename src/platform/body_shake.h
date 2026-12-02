#pragma once

#include "platform/head_motion.h"

#include <array>
#include <optional>

namespace rally::platform {

// Sacudida del ojo (lote 8, camara-sacudida): la carrocería vibra y la cámara la exagera, como en
// los juegos de rally. La cabeza (platform/head_motion) filtra justo esta banda; la sacudida es
// una clase aparte, con su estado, que se suma a ella al dibujar. Solo lee; se integra una vez
// por paso de 1/240 s (igual a 30 y a 60 fps) y se dibuja con el alpha de la pose.
//
// Signos (convenio de HeadOffset: pitch > 0 mira arriba, roll > 0 se inclina a la derecha): la
// sacudida exagera el movimiento de la carrocería. Vertical: −aceleración (el ojo se queda atrás).
// Cabeceo: −(delanteras − traseras): comprimir delante baja la nariz. Alabeo: +(derechas −
// izquierdas): comprimir a la derecha inclina a la derecha.
//
// Tres canales (vertical, cabeceo, alabeo), cada uno un paso alto de 2.º orden a kShakeHighpass
// seguido de un paso bajo de 2.º orden a kShakeLowpass (Butterworth). Salida = ganancia × filtro
// (entrada) con límite suave. El paso bajo está en 16 Hz y no en 25: el modo de 30 fps solo
// muestra hasta 15 Hz (a 20 Hz aún pasa el 53 % de la amplitud: se reduce, no se quita) y lo de
// encima se doblaría (20 Hz se vería como 10 Hz).

// Lote 9 (ajustes-plataforma): la mitad de la ganancia de camara-sacudida (Lucas, prueba del lote
// 8: «marea más que ayuda», la intensidad, «menos»), con el tope en ±1 cm y ±0,4°. Las ganancias de
// debajo son las de antes por esta intensidad.
inline constexpr double kShakeIntensity = 0.5;
inline constexpr double kShakeHighpass = 4.0;   // Hz
inline constexpr double kShakeLowpass = 16.0;   // Hz
inline constexpr double kShakeInputClamp = 4.0; // g: recorte de la aceleración antes de filtrar
// Ganancias: vertical por m/s² de aceleración; cabeceo y alabeo por m/s de velocidad de la
// suspensión (diferencia delante-detrás e izquierda-derecha de las ruedas).
inline constexpr double kShakeGainUp = 0.0032 * kShakeIntensity;           // m/(m/s²)
inline constexpr double kShakeGainPitch = 1.0 * kDegree * kShakeIntensity; // rad/(m/s)
inline constexpr double kShakeGainRoll = 1.0 * kDegree * kShakeIntensity;  // rad/(m/s)
inline constexpr double kShakeLimitUp = 0.010;                             // m
inline constexpr double kShakeLimitAngle = 0.4 * kDegree;                  // rad

struct ShakeInput {
    double up_accel = 0.0;    // m/s²: aceleración vertical de la carrocería (en bruto)
    double pitch_speed = 0.0; // m/s: (delanteras − traseras)/2 de la velocidad de suspensión
    double roll_speed = 0.0;  // m/s: (derechas − izquierdas)/2
};

class BodyShake {
public:
    // Un paso de 1/240 s.
    void step(const ShakeInput& input);
    // A cero (recolocar, reconstruir el mundo): sin salto de interpolación.
    void reset();
    const HeadOffset& previous() const { return previous_; }
    const HeadOffset& current() const { return current_; }
    HeadOffset drawn(double alpha) const { return lerp(previous_, current_, alpha); }

    static constexpr int kChannels = 3;

private:
    struct Biquad {
        double z1 = 0.0;
        double z2 = 0.0;
    };
    std::array<Biquad, kChannels> high_{};
    std::array<Biquad, kChannels> low_{};
    HeadOffset previous_;
    HeadOffset current_;
};

// Lo que se dibuja del ojo (F9): nada con la cabeza apagada; a ciegas (el microrrelieve delataría
// la superficie) y con --golden (las capturas no cambian), la cabeza tal cual, sin sumar ceros;
// si no, la cabeza más la sacudida.
std::optional<HeadOffset> eye_offset(bool head_on, bool blind, bool golden, const HeadOffset& head,
                                     const HeadOffset& shake);

} // namespace rally::platform
