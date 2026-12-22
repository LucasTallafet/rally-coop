#pragma once

#include "sim/stage_axis.h"
#include "sim/stage_ground.h"

#include <cstddef>
#include <cstdint>
#include <limits>
#include <vector>

namespace rally::gen {

// Capa 1 del validador de tramos (docs/02-arquitectura.md §6.4; tarea validador-geometria, lote
// 12): dice, en milisegundos, si el esqueleto de un tramo es geométricamente posible. Mira la
// planta con las prolongaciones de StageTrack (entrada y frenada, sim/stage_track.h), el alzado
// y el peralte, sin Jolt y sin la capa de irregularidad (el esqueleto, como pose()).
//
// En la planta rechaza lo que StageTrack::build no carga por la geometría (respuesta del consultor
// al lote 12, opción C): la separación y el pliegue usan las cifras de la banda de entorno
// (sim/stage_ground.h), que son las que hoy mandan sobre las validaciones 1 y 2 de stage_track.cpp.
// No ve dos partes con |Δs| ≤ pass_gap que se acercan (la banda las mira desde |Δs| > 1 m), salvo
// con el pliegue y el lazo.

// Margen de muestreo del hueco entre partes (m). La capa 1 mide el hueco en muestras de ≤ 0,5 m y
// en el pie de cada una sobre la otra parte; entre dos arcos enfrentados el mínimo verdadero puede
// caer entre muestras de los dos, y entonces el hueco medido sale de más: como mucho 6,8 mm en 1760
// horquillas con arcos enfrentados de R 6 a 12 m (respuesta 2 del consultor al lote 12, §1a). Con
// 1 cm, lo que la capa 1 acepta lo carga StageTrack::build. No hace falta refinar el mínimo.
inline constexpr double kSampleMargin = 0.01;

// Límites de la capa 1. Los de pendiente y radios verticales son provisionales: el lote 13 los
// sustituye por el percentil 99 del banco de tramos reales.
struct GeometryLimits {
    // |Δs| a partir del que dos puntos son partes distintas del tramo (m): kPassGap de
    // sim/stage_track.cpp (validación 2).
    double pass_gap = 50.0;
    // Hueco mínimo entre los arcenes de dos partes (m): la cuneta y un talud mínimo a cada lado
    // del eje medio, lo que pide la banda de StageTrack::build (3,1 m; «Dos núcleos necesitan ≥
    // 3,1 m», 02 §6.6), más kSampleMargin: 3,11 m. Provisional hasta medir los tramos reales
    // (lote 13). Con un desnivel entre las cabezas de las cunetas, el muro de la banda (≤ 80°)
    // pide además 2·kStageDitchWidth + desnivel/kStageWallMaxSlope en los pares con hueco ≤
    // kWallGap.
    double min_gap = 2.0 * (sim::kStageDitchWidth + sim::kStageBandMinTalud) + kSampleMargin;
    // Pliegue: del borde interior del núcleo al centro de curvatura, R − núcleo ≥ fold_margin (m).
    // La cuneta y el talud mínimo tienen que caber antes del centro (la banda de
    // StageTrack::build): 1,55 m, más que los 0,5 m de la validación 1 de stage_track.cpp. Con
    // pendiente o con el abanico de un arco cerrado, el muro de la banda pide además
    // kStageDitchWidth + √((cabeza'·R)² + (cabeza − centro)²)/kStageWallMaxSlope.
    double fold_margin = sim::kStageDitchWidth + sim::kStageBandMinTalud;
    // |pendiente| máxima (tanto por uno). Provisional (lote 12).
    double max_grade = 0.16;
    // Radio mínimo de las curvas verticales convexas (crestas) y cóncavas (vaguadas), m.
    // Provisionales (lote 12).
    double min_crest_radius = 150.0;
    double min_sag_radius = 100.0;
    // Cambio máximo del ritmo del peralte en una junta (tanto por uno por metro): 13,2/t_F %/m con
    // t_F = 9 m (02 §6.6, avisos aceptados: la explanada deja un escalón de más de 40 mm).
    double max_bank_rate_change = 0.132 / 9.0;
};

enum class GeometryFailureKind : std::uint8_t {
    SelfIntersection, // núcleos solapados (hueco < 0) de dos partes con |Δs| > pass_gap
    Loop,             // una racha de curvatura del mismo signo gira 2π o más
    Fold,             // R − núcleo interior < fold_margin (o lo que pide el muro)
    Separation,       // 0 ≤ hueco < el exigido, entre dos partes con |Δs| > pass_gap
    Grade,            // |pendiente| > max_grade
    CrestRadius,      // R_v convexo < min_crest_radius (un PIV sin curva da 0)
    SagRadius,        // R_v cóncavo < min_sag_radius (ídem)
    BankRateChange,   // |cambio del ritmo del peralte| > max_bank_rate_change en una junta
};

const char* geometry_failure_name(GeometryFailureKind kind);

// Un fallo. Las unidades de value y limit dependen del tipo:
// - SelfIntersection: el hueco más negativo (m) frente a 0;
// - Separation: el hueco (m) frente al exigido, en el par que más le falta;
// - Loop: el giro de la racha (rad) frente a 2π;
// - Fold: R − núcleo interior (m) frente a lo exigido, en el punto que más le falta;
// - Grade: la mayor |pendiente| frente a max_grade;
// - CrestRadius y SagRadius: R_v (m) frente a su mínimo;
// - BankRateChange: |cambio del ritmo| (1/m) frente a max_bank_rate_change.
struct GeometryFailure {
    GeometryFailureKind kind = GeometryFailureKind::SelfIntersection;
    double s_begin = 0.0; // intervalo de s (en una junta o un PIV sin curva, los dos iguales)
    double s_end = 0.0;
    // Autointersección y separación: el intervalo de la otra parte. Si no, el mismo de arriba.
    bool paired = false;
    double other_begin = 0.0;
    double other_end = 0.0;
    double s = 0.0;       // el peor punto
    double other_s = 0.0; // su pareja (sin pareja, = s)
    double value = 0.0;
    double limit = 0.0;
};

// Diagnóstico de todo el tramo, también si no falla nada (para el informe y para el lote 13).
struct GeometryStats {
    static constexpr double kNone = std::numeric_limits<double>::infinity();
    std::size_t samples = 0;
    // El menor hueco entre arcenes de dos partes con |Δs| > pass_gap a menos de kWallGap (más el
    // hueco exigido si es mayor), su par y la distancia de eje a eje en ese par (kNone si no hay
    // ninguna tan cerca).
    double min_gap = kNone;
    double min_gap_s = 0.0;
    double min_gap_other_s = 0.0;
    double min_gap_axis_distance = kNone;
    // La menor distancia de eje a eje entre partes, con el mismo alcance.
    double min_axis_distance = kNone;
    double min_axis_s = 0.0;
    double min_axis_other_s = 0.0;
    // La menor holgura (hueco − exigido) entre partes, con su par, el hueco, lo exigido y el
    // desnivel entre las cabezas de las cunetas que miran a la otra.
    double min_slack = kNone;
    double min_slack_s = 0.0;
    double min_slack_other_s = 0.0;
    double min_slack_gap = 0.0;
    double min_slack_required = 0.0;
    double min_slack_rise = 0.0;
    // La menor holgura del pliegue (R − núcleo interior − exigido), con su s y lo exigido.
    double min_fold_slack = kNone;
    double min_fold_slack_s = 0.0;
    double min_fold_slack_required = 0.0;
    double max_grade = 0.0; // |pendiente|
    double max_grade_s = 0.0;
    double min_crest_radius = kNone;
    double min_crest_s = 0.0;
    double min_sag_radius = kNone;
    double min_sag_s = 0.0;
    double max_bank_rate_change = 0.0;
    double max_bank_rate_change_s = 0.0;
    double max_turn = 0.0; // el mayor giro de una racha de curvatura del mismo signo (rad)
    double max_turn_s = 0.0;
    // Rachas adicionales agrupadas para acotar la memoria del informe. Tras las primeras
    // `samples` componentes de pares, las que se cierran en la misma fila y son del mismo
    // tipo comparten intervalos y peor par. Cero si cada componente tiene su propio fallo.
    std::size_t coalesced_pair_runs = 0;
};

// Hueco hasta el que la banda hace muro con la otra parte (m): el eje medio a ≤ kStageBandMeet de
// cada borde. Más allá solo cuenta min_gap. Es también el alcance de las estadísticas del hueco.
inline constexpr double kWallGap = 2.0 * sim::kStageBandMeet;

struct GeometryReport {
    // Ordenados por (s_begin, other_begin, kind). Los demás campos deshacen los empates.
    std::vector<GeometryFailure> failures;
    GeometryStats stats;
    bool ok() const { return failures.empty(); }
};

// La capa 1 sobre un eje ya leído (StageAxis::parse). Pura: no lanza ni aborta; con el mismo eje y
// los mismos límites da el mismo informe, bit a bit. Reserva memoria: al generar o al cargar.
GeometryReport validate_geometry(const sim::StageAxis& axis, const GeometryLimits& limits = {});

} // namespace rally::gen
