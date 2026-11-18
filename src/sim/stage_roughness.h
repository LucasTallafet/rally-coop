#pragma once

#include "sim/reference_speed.h"
#include "sim/stage_irregularity.h"

#include <array>
#include <cstdint>
#include <vector>

namespace rally::sim {

// Capa de irregularidad, parte B (tarea irregularidad-b, lote 8; docs/02-arquitectura.md §6.1):
// lo que la rueda nota de la carretera más corto que la malla, y la banda media. Todo va por h,
// como el microrrelieve (sim/stage_ground.h), y nada mueve la malla:
// - banda media: ondas de 8–20 m en s, en todo el núcleo, con la escala σ(s) y una ganancia local
//   g(s) para que la ondulación más la banda cumplan |z''|·v_ref(s)² ≤ kStageVerticalAccelLimit
//   (y no despeguen en las crestas que limitan v_ref);
// - baches sueltos: hoyos y lomos (1 − x²)² en s y en t, en una lista hecha al cargar; su hondo
//   lo limita la transferencia de carga de la referencia en el sitio (para no hacer tope);
// - roderas: dos rodadas y un caballón en medio, apagadas en las curvas cerradas y en asfalto;
// - tabla de lavar: dos ondas cortas en las frenadas del perfil de referencia en grava y tierra,
//   apagadas donde v_ref/λ pasa de kStageWashboardFullHz.
// Todo sale de la semilla del tramo (Pcg32, flujos 7–10), de la escala por s de hoy, del esqueleto
// y de ReferenceSpeedProfile (del esqueleto: no del coche). Se calcula al cargar; las consultas no
// reservan ni guardan nada. Un tramo sin las líneas nuevas no tiene parte B (active() = false) y
// la rueda no suma nada: su suelo es el del lote 7 bit a bit.

// Flujos de Pcg32 (los 7 canales de StageIrregularity usan 0–6).
inline constexpr std::uint64_t kStageBandStream = 7;
inline constexpr std::uint64_t kStageBumpStream = 8;
inline constexpr std::uint64_t kStageRutStream = 9;
inline constexpr std::uint64_t kStageWashboardStream = 10;

// Rejilla de las tablas por s: la de ReferenceSpeedProfile (1 m desde −kStageEntryLength).
// Banda media: la ganancia local, en una rejilla de kStageBandGainStep con paso suave entre puntos.
inline constexpr double kStageBandGainStep = 10.0;   // m
inline constexpr double kStageBandGainWindow = 10.0; // m: ventana a cada lado de cada punto
inline constexpr double kStageBandGainShare = 0.92;  // del límite (lo demás, para las derivadas)
inline constexpr double kStageBandGainSlope = 0.01;  // |Δg| por m de s, como mucho
inline constexpr double kStageCrestShare = 0.95;     // de g: la cresta con la banda, como mucho
// La comprobación con las derivadas de g: lo medido × 1,02 ≤ esto × el límite; si no, los dos
// puntos de alrededor × kStageBandGainLower, hasta kStageBandGainPasses vueltas.
inline constexpr double kStageBandGainCheck = 0.98;
inline constexpr double kStageBandGainLower = 0.8;
inline constexpr int kStageBandGainPasses = 20;

// Roderas: las rodadas del coche de referencia (la vía del 205, 1,43 m), no las del coche cargado.
inline constexpr double kStageRutOffset = 0.715;     // m del centro real a cada rodada
inline constexpr double kStageRutHalfWidth = 0.30;   // m: media rodada
inline constexpr double kStageRidgeHalfWidth = 0.35; // m: medio caballón
inline constexpr double kStageRidgeShare = 0.3;      // alto del caballón / hondo de la rodada
inline constexpr double kStageRutWaveMin = 40.0;     // λ de la variación lenta del hondo (m)
inline constexpr double kStageRutWaveMax = 120.0;
inline constexpr double kStageSurfaceRamp = 5.0; // m a cada lado de un cambio de [surface]

// Baches sueltos (prompt de irregularidad-b, «Qué hacer» 1).
inline constexpr double kStageBumpLengthMin = 0.6; // m a lo largo de s
inline constexpr double kStageBumpLengthMax = 2.0;
inline constexpr double kStageBumpWidthMin = 0.5; // m a lo ancho
inline constexpr double kStageBumpWidthMax = 1.5;
inline constexpr double kStageBumpHoleShare = 0.6;    // hoyos; el resto, lomos
inline constexpr double kStageBumpTrackShare = 0.7;   // en una rodada; el resto, en cualquier sitio
inline constexpr double kStageBumpTrackSpread = 0.25; // m a cada lado de la rodada
// Tope del hondo: el recorrido que queda desde el equilibrio delante (0,20 − 0,097 m) menos un
// margen de 0,02 m, menos el hundimiento por la transferencia de la referencia en el sitio: 0,0039
// m por m/s² (1100·0,45/2,54/2/25 013, frenada en el eje delantero; el peor de los dos ejes). Del
// 205 de referencia (data/cars/mid_awd_turbo.car), en constantes como ReferenceCar.
inline constexpr double kStageBumpTravelBudget = 0.083;      // m
inline constexpr double kStageBumpTransferPerAccel = 0.0039; // m por m/s²
// Sin baches en la zona de aterrizaje de los saltos de ReferenceSpeedProfile::jumps().
inline constexpr double kStageBumpJumpBefore = 10.0; // m antes de s_start
inline constexpr double kStageBumpJumpAfter = 40.0;  // m después de s_end
// Radio de búsqueda de los baches alrededor de la s del marco: la huella y su giro (m).
inline constexpr double kStageBumpSearch = 0.5;

// Tabla de lavar: media móvil de la envolvente de frenada (± m) y apagado por frecuencia (a 240
// Hz, 45 Hz son 5,3 muestras por ciclo).
inline constexpr double kStageWashboardRamp = 4.0;
inline constexpr double kStageWashboardFullHz = 45.0;
inline constexpr double kStageWashboardOffHz = 60.0;

// Un bache suelto: centro en (s, t) del esqueleto, largo y ancho (m) y hondo (m: < 0 hoyo, > 0
// lomo).
struct StageBump {
    double s = 0.0;
    double t = 0.0;
    double length = 0.0;
    double width = 0.0;
    double depth = 0.0;
};

// Lo que no cambia en la huella de una rueda en un paso: se calcula una vez por rueda
// (stage_rough_frame) y sirve para sus 9 muestras.
struct StageRoughFrame {
    bool active = false; // sin parte B: stage_rough_height da 0 sin mirar nada
    double center = 0.0; // t del centro real de la calzada
    double half_left = 0.0;
    double half_right = 0.0;
    double outer_left = 0.0; // del centro real al borde exterior del arcén
    double outer_right = 0.0;
    double band = 0.0;                 // banda media en la s del marco (m)
    double rut_depth = 0.0;            // hondo de las roderas (m)
    std::array<double, 2> washboard{}; // amplitud de cada onda de la tabla de lavar (m)
    std::uint32_t bump_first = 0;      // baches que pueden tocar la huella: [first, end)
    std::uint32_t bump_end = 0;
};

class StageTrack;
struct StageReliefFrame;

class StageRoughness {
public:
    // Desde la sección leída, el esqueleto, la capa del lote 7 y los bordes reales de `track`
    // (ya validado). Reserva memoria: al cargar. Sin parte B, vacía.
    static StageRoughness build(const StageTrack& track);

    bool active() const { return active_; }
    const ReferenceSpeedProfile& reference() const { return reference_; }
    // Banda media σ·g·W y sus derivadas en s (para la validación), con la escala de la capa del
    // tramo (StageTrack::irregularity). Sin reservas.
    StageJet band_jet(const StageIrregularity& irregularity, double s) const;
    // Solo el valor (lo que lee la rueda). Sin reservas.
    double band_value(const StageIrregularity& irregularity, double s) const;
    // La ganancia local de la banda en s.
    StageJet band_gain(double s) const;
    double rut_depth(double s) const;
    std::array<double, 2> washboard_gain(double s) const;
    const std::vector<StageWave>& band_waves() const { return band_; }
    const std::vector<StageWave>& washboard_waves() const { return washboard_; }
    const std::vector<StageBump>& bumps() const { return bumps_; }
    // Los baches cuyo centro puede estar a ≤ kStageBumpLengthMax/2 de [s0, s1]: [first, end).
    void bump_range(double s0, double s1, std::uint32_t& first, std::uint32_t& end) const;
    // Las s de la validación de la parte B: λmin/16 de la ondulación y la banda, ≤ 0,25 m.
    double probe_step(const StageIrregularity& irregularity) const;
    // FNV-1a de las ondas, las tablas y los baches.
    std::uint64_t hash() const;

private:
    // Índice de la muestra de la rejilla del perfil en o antes de s y fracción.
    void locate(double s, std::size_t& i, double& frac) const;

    bool active_ = false;
    ReferenceSpeedProfile reference_;
    std::vector<StageWave> band_;
    double band_lambda_min_ = 0.0;
    std::vector<double> gain_; // en s_begin + kStageBandGainStep·i
    double gain_s0_ = 0.0;
    std::vector<StageWave> washboard_;
    std::vector<float> rut_;                 // hondo por muestra (m)
    std::vector<std::array<float, 2>> wash_; // amplitud de cada onda por muestra (m)
    std::vector<StageBump> bumps_;           // ordenados por s
    std::vector<std::uint32_t> bump_bucket_; // primer bache con s ≥ inicio del cubo − 1 m
    double s_begin_ = 0.0;
    double step_ = kReferenceStep;
};

// Las partes de lo que nota la rueda en un punto (m, + hacia arriba), para que el dibujo
// (irregularidad-b-dibujo) distinga el hoyo, el lomo, el caballón y las rodadas. `sum` es lo que
// usa la física: band + washboard + ridge + rut + bump, en ese orden.
struct StageRoughSample {
    double band = 0.0;      // banda media
    double washboard = 0.0; // tabla de lavar
    double ridge = 0.0;     // caballón entre las rodadas (≥ 0)
    double rut = 0.0;       // rodadas (≤ 0)
    double bump = 0.0;      // baches sueltos (< 0 hoyo, > 0 lomo)
    double sum = 0.0;
};

// Marco de la parte B de una rueda desde el del microrrelieve (stage_relief_frame). Sin reservas.
StageRoughFrame stage_rough_frame(const StageTrack& track, const StageReliefFrame& frame);
// Lo que la rueda nota de la parte B en el punto (s, t) del marco (m, + hacia arriba): la misma
// función para la física (CarWheelTester, con las 9 muestras de la huella) y el dibujo
// (irregularidad-b-dibujo). Sin Jolt ni SimWorld en la firma. Sin reservas.
double stage_rough_height(const StageTrack& track, const StageRoughFrame& frame, double s,
                          double t);
// Lo mismo, con sus partes. Sin reservas.
StageRoughSample stage_rough_parts(const StageTrack& track, const StageRoughFrame& frame, double s,
                                   double t);

} // namespace rally::sim
