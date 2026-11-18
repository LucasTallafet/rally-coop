#include "game/direction_changes.h"
#include "sim/rmath.h"
#include "sim/stage_axis.h"
#include "sim/stage_track.h"
#include "stage_driver.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

// El tramo de montaña escrito a mano (tarea tramo-largo, lote 8; data/stages/sierra.stage): que
// carga, su esqueleto frente a Medina Azahara (criterio 2, con la definición de cambio de
// dirección del juego, src/game/direction_changes.h) y el hash de su texto. El suelo con y sin la
// irregularidad está en test_stage_irregularity.cpp, la costura en test_stage_ground.cpp y el
// conductor de test y el hash del estado en test_stage_world.cpp.

using rally::game::DirectionChange;
using rally::sim::StageAxis;
using rally::sim::StageParseResult;
using rally::sim::StagePose;
using rally::sim::StagePrimitive;
using rally::sim::StageTrack;

namespace {

// StageAxis::hash() de sierra.stage («texto»: no depende de los finales de línea). Cambia si
// cambia el archivo; irregularidad-b lo actualiza (lote-8.md §2.1). Solo lo copian los tests de
// tests/sim.
// Irregularidad B (lote 8): 0x766a15b51a9cd150 (el de tramo-largo, que sigue dando el texto sin
// las líneas nuevas: kTramoLargoSierraAxisHash) → 0x30464ad8b883113d.
constexpr std::uint64_t kExpectedSierraAxisHash = 0x3046'4ad8'b883'113dull;
constexpr std::uint64_t kTramoLargoSierraAxisHash = 0x766a'15b5'1a9c'd150ull;

constexpr double kPi = 3.14159265358979323846;
// Horquilla del analizador (HAIRPIN_DEG de tools/stages/analyze.py): |giro| ≥ 150°.
constexpr double kHairpinAngle = 150.0 * kPi / 180.0;

std::string hex(std::uint64_t v) {
    char text[32];
    std::snprintf(text, sizeof(text), "0x%016llx", static_cast<unsigned long long>(v));
    return text;
}

StageTrack load(const std::string& text) {
    StageTrack track;
    const StageParseResult r = StageTrack::build(text, track);
    INFO(r.error);
    REQUIRE(r.ok);
    return track;
}

const StageTrack& sierra() {
    static const StageTrack track = load(rally::tests::sierra_stage_text());
    return track;
}

// Percentil con el método de distribution() de tools/stages/analyze.py: lineal, en q·(n − 1).
double percentile(std::vector<double> values, double q) {
    std::sort(values.begin(), values.end());
    const double pos = q * static_cast<double>(values.size() - 1);
    const std::size_t lo = static_cast<std::size_t>(std::floor(pos));
    const std::size_t hi = std::min(lo + 1, values.size() - 1);
    return values[lo] + (values[hi] - values[lo]) * (pos - static_cast<double>(lo));
}

// Radio mínimo de un cambio: 1/max|κ| en [s_start, s_end]. La curvatura es lineal en cada
// primitiva, así que el máximo está en un extremo de lo que cada primitiva tiene dentro.
double min_radius(const StageAxis& axis, const DirectionChange& c) {
    double most = 0.0;
    for (const StagePrimitive& p : axis.primitives()) {
        const double a = std::max(p.s0, c.s_start);
        const double b = std::min(p.s0 + p.length, c.s_end);
        if (!(b > a)) {
            continue;
        }
        const auto at = [&p](double s) {
            return p.curvature0 + (p.curvature1 - p.curvature0) * (s - p.s0) / p.length;
        };
        most = std::max(most, std::max(std::abs(at(a)), std::abs(at(b))));
    }
    return 1.0 / most;
}

} // namespace

TEST_CASE("stage_sierra: the stage loads in format 2 with its layer, 3500 to 4030 m long") {
    // Criterio 1 y punto 2 del prompt: carga sin errores del validador, formato 2 con la
    // irregularidad, longitud en [3500, 4030] m (revisión, cambio 2), salida y meta en rectas de
    // al menos 80 m, tres parciales (múltiplos de 1000 m ≤ L − 200) y el centro de la caja del
    // tramo cerca del origen (revisión, cambio 10).
    const StageTrack& track = sierra();
    const StageAxis& axis = track.axis();
    const double length = axis.length();
    MESSAGE("sierra: ", axis.name(), ", ", length, " m, ", axis.primitives().size(),
            " primitivas, hash del texto ", hex(axis.hash()));
    CHECK(axis.format() == 2);
    CHECK(axis.irregularity().present);
    CHECK(length >= 3500.0);
    CHECK(length <= 4030.0);
    const StagePrimitive& first = axis.primitives().front();
    const StagePrimitive& last = axis.primitives().back();
    CHECK(first.curvature0 == 0.0);
    CHECK(first.curvature1 == 0.0);
    CHECK(first.length >= 80.0);
    CHECK(last.curvature0 == 0.0);
    CHECK(last.curvature1 == 0.0);
    CHECK(last.length >= 80.0);
    int splits = 0;
    for (double s = 1000.0; s <= length - 200.0; s += 1000.0) {
        ++splits;
    }
    CHECK(splits == 3);
    double min_x = 1e9;
    double max_x = -1e9;
    double min_z = 1e9;
    double max_z = -1e9;
    for (double s = track.s_begin(); s <= track.s_end(); s += 1.0) {
        const StagePose p = track.pose(s);
        min_x = std::min(min_x, p.x);
        max_x = std::max(max_x, p.x);
        min_z = std::min(min_z, p.z);
        max_z = std::max(max_z, p.z);
    }
    const double cx = 0.5 * (min_x + max_x);
    const double cz = 0.5 * (min_z + max_z);
    MESSAGE("caja del tramo: x ", min_x, "…", max_x, ", z ", min_z, "…", max_z, "; centro (", cx,
            ", ", cz, ")");
    CHECK(std::abs(cx) <= 25.0);
    CHECK(std::abs(cz) <= 25.0);
}

TEST_CASE("stage_sierra: the hash of the text is fixed") {
    const StageAxis& axis = sierra().axis();
    MESSAGE("hash del texto de sierra: ", hex(axis.hash()), " (kExpectedSierraAxisHash)");
    CHECK(axis.hash() == kExpectedSierraAxisHash);
    // P1 (irregularidad-b): sin las líneas nuevas, el de tramo-largo.
    StageAxis lote;
    REQUIRE(
        StageAxis::parse(rally::tests::without_part_b(rally::tests::sierra_stage_text()), lote).ok);
    CHECK(lote.hash() == kTramoLargoSierraAxisHash);
}

TEST_CASE("stage_sierra: the skeleton is within 30 percent of Medina Azahara") {
    // Criterio 2 (revisión, cambio 1): con la definición del juego (direction_changes, 5°), sobre
    // el esqueleto. Rangos ±30 % de tools/stages/datos/medina_azahara.json: cambios por km 7,74,
    // radio mínimo mediano 47,17 m y p10 19,55 m, pendiente p90 10,64 %; horquillas (≥ 150°), al
    // menos 3.
    const StageAxis& axis = sierra().axis();
    const std::vector<DirectionChange> changes = rally::game::direction_changes(axis);
    REQUIRE(!changes.empty());
    std::vector<double> radii;
    std::vector<double> angles;
    int hairpins = 0;
    for (const DirectionChange& c : changes) {
        radii.push_back(min_radius(axis, c));
        angles.push_back(std::abs(c.angle) * 180.0 / kPi);
        hairpins += std::abs(c.angle) >= kHairpinAngle ? 1 : 0;
    }
    std::vector<double> grades;
    double up = 0.0;
    double down = 0.0;
    double previous = axis.pose(0.0).y;
    for (double s = 0.0; s <= axis.length(); s += 1.0) {
        const StagePose p = axis.pose(s);
        grades.push_back(100.0 * std::abs(p.grade));
        up += std::max(0.0, p.y - previous);
        down += std::max(0.0, previous - p.y);
        previous = p.y;
    }
    const double per_km = static_cast<double>(changes.size()) / (axis.length() / 1000.0);
    const double radius_median = percentile(radii, 0.5);
    const double radius_p10 = percentile(radii, 0.1);
    const double grade_median = percentile(grades, 0.5);
    const double grade_p90 = percentile(grades, 0.9);
    MESSAGE("sierra: ", changes.size(), " cambios (", per_km, " por km; 5,42–10,06), radio mínimo ",
            "mediano ", radius_median, " m (33,0–61,3) y p10 ", radius_p10, " m (13,7–25,4), ",
            hairpins, " horquillas (≥ 3), ángulo mediano ", percentile(angles, 0.5),
            "°, pendiente mediana ", grade_median, " % y p90 ", grade_p90,
            " % (7,45–13,83), desnivel +", up, " / −", down, " m");
    for (std::size_t i = 0; i < changes.size(); ++i) {
        MESSAGE("  cambio ", i + 1, ": s ", changes[i].s_start, "–", changes[i].s_end, ", ",
                changes[i].angle * 180.0 / kPi, "°, R mínimo ", radii[i], " m");
    }
    CHECK(per_km >= 7.74 * 0.7);
    CHECK(per_km <= 7.74 * 1.3);
    CHECK(radius_median >= 47.17 * 0.7);
    CHECK(radius_median <= 47.17 * 1.3);
    CHECK(radius_p10 >= 19.55 * 0.7);
    CHECK(radius_p10 <= 19.55 * 1.3);
    CHECK(grade_p90 >= 10.64 * 0.7);
    CHECK(grade_p90 <= 10.64 * 1.3);
    CHECK(hairpins >= 3);
}
