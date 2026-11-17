#pragma once

#include "sim/stage_axis.h"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace rally::sim {

// Velocidad de referencia del tramo (tarea velocidad-referencia, lote 8; docs/01 §5.1 y
// docs/05, «Velocidad de referencia»): un perfil v_ref(s) en grava seca de referencia, sacado del
// esqueleto (StageAxis, sin la irregularidad) con un coche de referencia fijo. Puro y
// determinista (por rmath), calculado una vez al cargar y guardado por muestras de s a paso fijo.
// No entra en el paso de la simulación ni en SimWorld: lo usan los límites de la irregularidad,
// la nota del copiloto bot y, en la fase 4, el piloto IA (docs/02 §6.4).
//
// Mecanismo, por muestra:
// - Límite local v_lim(s), el mismo para el giro y para la cresta:
//     tan θ = −bank · signo(κ) (peralte a favor de la curva > 0; convención de StagePose),
//     f = (μ + tan θ) / (1 − μ·tan θ),
//     κ_v = max(0, −y'') (convexo: cresta),
//     v_lim² = g·f / (|κ| + κ_v·f).
//   Con κ_v = 0 es v² = g·R·(μ + tan θ)/(1 − μ·tan θ); con κ = 0, v² = g/κ_v (no despegar). Sin
//   curva ni cresta, o con 1 − μ·tan θ ≤ 0, el tope de velocidad; con μ + tan θ ≤ 0, min_speed.
//   Se acota a [min_speed, top_speed]. En las prolongaciones del tramo (s < 0 y s > L), el tope.
// - Pasada hacia delante desde la salida parada (start_s) con a(v) = accel·(1 − v/top_speed) y
//   hacia atrás desde v = 0 al final de la frenada tras la meta, con brake; las dos por la elipse
//   de adherencia: lo longitudinal se multiplica por √(1 − u²), con u = v²·(|κ| + κ_v·f)/(g·f) el
//   uso de la adherencia (u = 1 en el límite: en un arco a tope no se acelera ni se frena). La
//   elipse se evalúa en la muestra de la que parte cada paso.
// - v_ref = min(hacia delante, hacia atrás).

// Paso de la rejilla del perfil (m).
inline constexpr double kReferenceStep = 1.0;

// El coche de referencia (revisión de la tarea, cambio 1): constantes, no se lee de data/cars/,
// para que v_ref (y con ella el suelo de los tramos con irregularidad) no dependa del coche
// elegido ni de sus ajustes. Los valores salen de data/cars/mid_awd_turbo.car (el 205). Los
// consumidores (irregularidad-b, bot-copiloto) usan el de por defecto; otro coche, solo en tests.
struct ReferenceCar {
    double mu = 0.72;         // [tire.gravel] mu_peak, a la carga nominal F_z0 = m·g/4
    double top_speed = 58.37; // m/s: 8200 rpm · 2π/60 · 0,31 m / 4,56 (5ª y grupo): 210 km/h
    double accel = 4.0;       // m/s² a v = 0; baja lineal hasta 0 en top_speed. De partida
    double brake = 7.0;       // m/s² en grava (≈ 0,72·g). De partida
    double gravity = 9.81;    // m/s²
    double min_speed = 1.0;   // m/s: suelo de v_lim (contraperalte que no deja girar)
    double start_s = -5.0;    // m: la salida, parada (docs/05, «Pasada del tramo»); en [−20, 0)

    // Aceleración de referencia en recta a v (m/s²): accel · max(0, 1 − v/top_speed).
    double accel_at(double v) const;
};

// Qué limita v_ref en una muestra.
enum class ReferenceLimit : std::uint8_t {
    Start = 0,    // antes de la salida (s ≤ start_s): parado
    Accelerating, // la pasada hacia delante (aceleración desde lo anterior)
    Braking,      // la pasada hacia atrás (frenada para lo que viene)
    Lateral,      // v = v_lim por el giro
    Crest,        // v = v_lim, y el término de cresta pesa más que el giro (κ_v·f ≥ |κ|)
};
// (Sin «tope de velocidad»: con a(v) = accel·(1 − v/top_speed) el perfil se acerca al tope y no
// llega nunca; el crucero en recta es Accelerating.)

// La nota de la escala de docs/01 §5.1. Mismos valores que game::NoteGrade (G1 = 1 … Hairpin):
// el juego la traduce con static_assert.
enum class ReferenceGrade : std::uint8_t { G1 = 1, G2, G3, G4, G5, G6, Hairpin };

// Velocidad de paso de un cambio de dirección [s_start, s_end].
struct ReferenceCornerSpeed {
    // El mínimo de v_lim (la que permite la geometría: radio, peralte y cresta), en la rejilla y
    // en los StageAxis::breaks() dentro del intervalo. Es la que da la nota (decisión provisional
    // del carril: docs/01 §5.1 dice que la nota describe la geometría).
    double local_min = 0.0;
    double local_min_s = 0.0;
    // El mínimo de v_ref en la rejilla: además cuenta lo que deja la aceleración desde la curva
    // anterior y la frenada para la siguiente.
    double profile_min = 0.0;
    double profile_min_s = 0.0;
};

// Un tramo donde el tope de cresta es lo que limita: sin él, el perfil despegaría
// (v_libre²·κ_v > g). El tope vale siempre; la lista solo informa («salto», con su s).
struct ReferenceJump {
    double s_start = 0.0;
    double s_end = 0.0;
    double vertical_curvature = 0.0; // la mayor κ_v (1/m, convexo +) del tramo
    double speed = 0.0;              // m/s: el mínimo de v_ref en el tramo
    double speed_free = 0.0;         // m/s: el máximo del perfil sin el término de cresta
};

class ReferenceSpeedProfile {
public:
    // Al cargar (reserva memoria). Cubre [−kStageEntryLength, L + kStageRunoffLength] con
    // muestras cada kReferenceStep desde −kStageEntryLength (la última, en o tras el final).
    static ReferenceSpeedProfile build(const StageAxis& axis, const ReferenceCar& car = {});

    // Consultas: sin reservas, O(1); s se acota a la rejilla (NaN da el principio).
    // v_ref(s), interpolada: solo en el sentido del tramo y desde la salida parada (cerca de
    // start_s vale ≈ 0).
    double speed(double s) const;
    // v_lim(s), interpolada: no depende del sentido ni de lo anterior; es la que deben usar los
    // límites que valen en los dos sentidos (la sesión tiene dos pasadas en sentido contrario).
    double local_limit(double s) const;
    // El límite activo de la muestra en o antes de s.
    ReferenceLimit active_limit(double s) const;

    double s_begin() const { return s_begin_; }
    double step() const { return step_; }
    std::size_t sample_count() const { return speed_.size(); }
    double sample_s(std::size_t i) const { return s_begin_ + step_ * static_cast<double>(i); }
    double sample_speed(std::size_t i) const { return speed_[i]; }
    double sample_local_limit(std::size_t i) const { return local_[i]; }
    ReferenceLimit sample_active_limit(std::size_t i) const { return limit_[i]; }

    // Sin reservas. Las mínimas dentro de [s_start, s_end]: las muestras de dentro y los dos
    // extremos, interpolados (y, para local_min, los breaks de dentro). Empate: la primera s.
    ReferenceCornerSpeed corner_speed(double s_start, double s_end) const;
    // Tiempo de referencia (s): ∫ ds / v_ref de s = 0 a la meta.
    double reference_time() const { return time_; }
    const std::vector<ReferenceJump>& jumps() const { return jumps_; }
    // FNV-1a de las muestras (v_ref, v_lim y el límite), del tiempo y de los saltos.
    std::uint64_t hash() const;

private:
    struct BreakLimit {
        double s = 0.0;
        double local = 0.0;
    };

    // Índice de la muestra en o antes de s y fracción hasta la siguiente.
    void locate(double s, std::size_t& i, double& frac) const;

    double s_begin_ = 0.0;
    double step_ = kReferenceStep;
    double length_ = 0.0;
    double time_ = 0.0;
    std::vector<double> speed_;
    std::vector<double> local_;
    std::vector<ReferenceLimit> limit_;
    std::vector<BreakLimit> breaks_;
    std::vector<ReferenceJump> jumps_;
};

// La nota de docs/01 §5.1 para una velocidad de paso (m/s) y el giro del cambio (rad, con signo):
// H si |giro| ≥ 135° y v < 45 km/h; si no, 6 desde 130 km/h, 5 desde 105, 4 desde 85, 3 desde 65,
// 2 desde 45 y 1 por debajo (el límite inferior entra en la nota).
ReferenceGrade reference_grade(double speed, double angle);

} // namespace rally::sim
