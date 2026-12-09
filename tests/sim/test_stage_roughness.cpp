#include "band_report.h"
#include "car_worlds.h"
#include "new_counter.h"
#include "sim/jolt_runtime.h"
#include "sim/sim_world.h"
#include "sim/stage_axis.h"
#include "sim/stage_ground.h"
#include "sim/stage_roughness.h"
#include "sim/stage_track.h"
#include "sim/test_zone.h"
#include "stage_driver.h"
#include "vibration.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

// La capa de irregularidad, parte B (tarea irregularidad-b, lote 8; sim/stage_roughness.h): las
// líneas nuevas del formato 2, P1 (sin ellas, el suelo del lote 7), el suelo de la malla, el
// determinismo, los límites (criterio 5), los baches, la función de la rueda (sus partes, sus
// reservas y su coste) y la premisa P-a (la rueda nota formas de 0,4–2 m). Los criterios 1–3 con
// el mundo están en test_stage_world.cpp.

using rally::sim::StageAxis;
using rally::sim::StageChannel;
using rally::sim::StageGround;
using rally::sim::StageParseResult;
using rally::sim::StageRoughness;
using rally::sim::StageTrack;

namespace {

// StageRoughness::hash() de lazadas_irregular.stage: el mismo en Debug y en Release. Cambia si
// cambia la parte B, el esqueleto, la capa del lote 7, el perfil de referencia o el archivo; solo
// lo copian los tests de tests/sim (lote-8.md §2.1).
constexpr std::uint64_t kExpectedRoughnessHash = 0x60bb'1db2'2bbc'af10ull;
// StageGround::hash() de lazadas_irregular.stage del lote 7 (test_stage_irregularity.cpp): la parte
// B va por h y no mueve la malla.
constexpr std::uint64_t kLote7IrregularGroundHash = 0x02a6'755f'b2ba'b28cull;
// Lo mismo en sierra.stage: el hash de su parte B y el de su suelo de tramo-largo
// (kExpectedSierraGroundHash de test_stage_irregularity.cpp), que no cambia.
constexpr std::uint64_t kExpectedSierraRoughnessHash = 0xb0cc'2d2b'f219'9fa3ull;
constexpr std::uint64_t kTramoLargoSierraGroundHash = 0xb343'1ec6'a5f3'3a8full;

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

std::string straight_stage(double length = 300.0) {
    return rally::tests::simple_stage("straight " + rally::tests::stage_number(length) + "\n",
                                      length);
}

std::string with_body(const std::string& stage, const std::string& body) {
    return rally::tests::with_irregularity(stage, body);
}

int line_of(const std::string& text, const std::string& line) {
    const std::size_t at = text.find(line);
    REQUIRE(at != std::string::npos);
    return 1 + static_cast<int>(
                   std::count(text.begin(), text.begin() + static_cast<std::ptrdiff_t>(at), '\n'));
}

const std::string& irregular_text() { return rally::tests::lazadas_irregular_stage_text(); }

} // namespace

// --- El formato ---------------------------------------------------------------------------------

TEST_CASE("stage_roughness: format 2 reads the four new lines") {
    StageAxis axis;
    const StageParseResult r = StageAxis::parse(
        with_body(straight_stage(), "seed 1\nband 0.05 8 20\nwashboard 0.015 0.4 0.8\n"
                                    "bumps 0.03 0.08 4\nruts 0.02 0.04\n"),
        axis);
    INFO(r.error);
    REQUIRE(r.ok);
    const rally::sim::StageIrregularitySpec& spec = axis.irregularity();
    CHECK(spec.part_b());
    CHECK(spec.band_present);
    CHECK(spec.band.amplitude == 0.05);
    CHECK(spec.band.wavelength_max == 20.0);
    CHECK(spec.washboard_present);
    CHECK(spec.washboard.wavelength_min == 0.4);
    CHECK(spec.bumps.present);
    CHECK(spec.bumps.max == 0.08);
    CHECK(spec.bumps.count == 4.0);
    CHECK(spec.ruts.present);
    CHECK(spec.ruts.min == 0.02);
    // Sin ellas, no hay parte B.
    StageAxis plain;
    REQUIRE(StageAxis::parse(with_body(straight_stage(), "seed 1\nheight 0.05 20 60\n"), plain).ok);
    CHECK_FALSE(plain.irregularity().part_b());
}

TEST_CASE("stage_roughness: every rule of the new lines fails with its line") {
    struct Case {
        const char* name;
        std::string body;
        std::string bad_line;
        const char* what;
    };
    const std::vector<Case> cases = {
        {"banda repetida", "seed 1\nband 0.05 8 20\nband 0.04 8 20\n", "band 0.04", "repetida"},
        {"banda negativa", "seed 1\nband -0.05 8 20\n", "band -0.05", "amplitud"},
        {"banda λmin < 1", "seed 1\nband 0.05 0.5 20\n", "band 0.05 0.5", "≥ 1 m"},
        {"banda λmax < λmin", "seed 1\nband 0.05 20 8\n", "band 0.05 20 8", "λmax"},
        {"tabla λmin < 0,3", "seed 1\nwashboard 0.01 0.2 0.8\n", "washboard 0.01 0.2", "≥ 0.3 m"},
        {"tabla λmax > 2", "seed 1\nwashboard 0.01 0.4 3\n", "washboard 0.01 0.4 3", "≤ 2 m"},
        {"tabla repetida", "seed 1\nwashboard 0.01 0.4 0.8\nwashboard 0.01 0.4 0.8\n",
         "washboard 0.01 0.4 0.8\n", "repetida"},
        {"baches hmin > hmax", "seed 1\nbumps 0.08 0.03 4\n", "bumps 0.08 0.03", "hmin ≤ hmax"},
        {"baches de más hondo", "seed 1\nbumps 0.03 0.2 4\n", "bumps 0.03 0.2", "≤ 0.15"},
        {"demasiados baches", "seed 1\nbumps 0.03 0.08 40\n", "bumps 0.03 0.08 40", "de 0 a 30"},
        {"baches con dos valores", "seed 1\nbumps 0.03 0.08\n", "bumps 0.03 0.08\n",
         "lleva 3 valores"},
        {"roderas de más hondo", "seed 1\nruts 0.02 0.2\n", "ruts 0.02 0.2", "≤ 0.10"},
        {"roderas repetidas", "seed 1\nruts 0.02 0.04\nruts 0.02 0.04\n", "ruts 0.02 0.04\n",
         "repetida"},
    };
    for (const Case& c : cases) {
        INFO(c.name);
        const std::string text = with_body(straight_stage(), c.body);
        StageAxis axis;
        const StageParseResult r = StageAxis::parse(text, axis);
        INFO(r.error);
        CHECK_FALSE(r.ok);
        // La línea que falla: la última aparición (las repetidas fallan en la segunda).
        const std::size_t at = text.rfind(std::string("\n") + c.bad_line);
        REQUIRE(at != std::string::npos);
        const int line = line_of(text.substr(0, at + 1) + "#", "#");
        CHECK(r.error.rfind("línea " + std::to_string(line) + ":", 0) == 0);
        CHECK(r.error.find(c.what) != std::string::npos);
    }
}

TEST_CASE("stage_roughness: the axis hash changes with every new value and not without them") {
    const auto hash_of = [](const std::string& text) {
        StageAxis axis;
        const StageParseResult r = StageAxis::parse(text, axis);
        INFO(r.error);
        REQUIRE(r.ok);
        return axis.hash();
    };
    // Sin líneas nuevas, el hash del lote 7: lazadas_irregular sin ellas da el de su archivo de
    // entonces (el texto sin la parte B es el del lote 7 más un comentario).
    const std::string base_body = "seed 5\nheight 0.05 20 60\n";
    const std::uint64_t lote7 = hash_of(with_body(straight_stage(), base_body));
    const std::string full = "band 0.05 8 20\nwashboard 0.015 0.4 0.8\nbumps 0.03 0.08 4\n"
                             "ruts 0.02 0.04\n";
    const std::uint64_t b = hash_of(with_body(straight_stage(), base_body + full));
    CHECK(b != lote7);
    CHECK(hash_of(rally::tests::without_part_b(with_body(straight_stage(), base_body + full))) ==
          lote7);
    for (const std::string& other :
         {std::string("band 0.06 8 20\nwashboard 0.015 0.4 0.8\nbumps 0.03 0.08 4\n"
                      "ruts 0.02 0.04\n"),
          std::string("band 0.05 8 21\nwashboard 0.015 0.4 0.8\nbumps 0.03 0.08 4\n"
                      "ruts 0.02 0.04\n"),
          std::string("band 0.05 8 20\nwashboard 0.016 0.4 0.8\nbumps 0.03 0.08 4\n"
                      "ruts 0.02 0.04\n"),
          std::string("band 0.05 8 20\nwashboard 0.015 0.4 0.8\nbumps 0.03 0.08 5\n"
                      "ruts 0.02 0.04\n"),
          std::string("band 0.05 8 20\nwashboard 0.015 0.4 0.8\nbumps 0.03 0.08 4\n"
                      "ruts 0.02 0.05\n"),
          std::string("band 0.05 8 20\nwashboard 0.015 0.4 0.8\nbumps 0.03 0.08 4\n"),
          std::string("band 0 8 20\n")}) {
        CHECK(hash_of(with_body(straight_stage(), base_body + other)) != b);
    }
}

// --- P1 y la malla ------------------------------------------------------------------------------

TEST_CASE("stage_roughness: without the new lines there is no part B and the ground is lote 7") {
    // P1 (revisión de la tarea, cambio 9; revisión del plan, cambio 8): sin las líneas nuevas, ni
    // perfil ni capa (inactiva) y el suelo de lazadas_irregular del lote 7; la U quita también
    // la parte B. Y con las líneas, la malla es la misma: la parte B va por h.
    const StageTrack lote7 = load(rally::tests::without_part_b(irregular_text()));
    CHECK_FALSE(lote7.roughness().active());
    CHECK(lote7.roughness().reference().sample_count() == 0);
    CHECK(lote7.roughness().bumps().empty());
    const std::uint64_t ground7 = StageGround::build(lote7).hash();
    const StageTrack full = load(irregular_text());
    CHECK(full.roughness().active());
    const std::uint64_t ground = StageGround::build(full).hash();
    MESSAGE("suelo sin las líneas nuevas ", hex(ground7), ", con ellas ", hex(ground));
    CHECK(ground7 == kLote7IrregularGroundHash);
    CHECK(ground == kLote7IrregularGroundHash);
    const StageTrack flat = load(rally::sim::stage_text_without_irregularity(irregular_text()));
    CHECK_FALSE(flat.roughness().active());
    CHECK_FALSE(load(rally::tests::lazadas_stage_text()).roughness().active());
    // sierra: el suelo de tramo-largo con las líneas y sin ellas.
    const StageTrack sierra = load(rally::tests::sierra_stage_text());
    const StageTrack sierra_lote =
        load(rally::tests::without_part_b(rally::tests::sierra_stage_text()));
    CHECK(sierra.roughness().active());
    CHECK_FALSE(sierra_lote.roughness().active());
    CHECK(StageGround::build(sierra).hash() == kTramoLargoSierraGroundHash);
    CHECK(StageGround::build(sierra_lote).hash() == kTramoLargoSierraGroundHash);
}

// --- Determinismo -------------------------------------------------------------------------------

TEST_CASE("stage_roughness: the same text gives the same layer and another seed another") {
    const std::uint64_t first = load(irregular_text()).roughness().hash();
    const std::uint64_t second = load(irregular_text()).roughness().hash();
    std::string other = irregular_text();
    other.replace(other.find("seed 20261113"), 13, "seed 20261114");
    const std::uint64_t reseeded = load(other).roughness().hash();
    MESSAGE("parte B de lazadas_irregular: ", hex(first),
            " (kExpectedRoughnessHash); otra semilla ", hex(reseeded));
    CHECK(first == second);
    CHECK(first == kExpectedRoughnessHash);
    CHECK(reseeded != first);
    const std::uint64_t sierra = load(rally::tests::sierra_stage_text()).roughness().hash();
    MESSAGE("parte B de sierra: ", hex(sierra), " (kExpectedSierraRoughnessHash)");
    CHECK(sierra == kExpectedSierraRoughnessHash);
}

// --- Criterio 5: los límites --------------------------------------------------------------------

namespace {

struct LimitScan {
    double worst = 0.0; // |z_o'' + z_b''|·v_ref² × 1,02 (m/s²)
    double worst_s = 0.0;
    // Cresta (revisión del plan, cambio 1): la convexidad de las bandas frente a lo que deja el
    // esqueleto, fuera de las zonas de los saltos.
    double crest_excess = 0.0; // max(0, convexa·v² × 1,02 − max(0, 0,95·g − κ_v·v²))
    double crest_excess_s = 0.0;
    int excluded = 0; // muestras en las zonas de los saltos
    double band_gain_min = 1.0;
    double band_gain_median = 1.0;
};

LimitScan scan_limits(const StageTrack& track) {
    const StageRoughness& rough = track.roughness();
    const rally::sim::StageIrregularity& irr = track.irregularity();
    const rally::sim::ReferenceSpeedProfile& ref = rough.reference();
    LimitScan out;
    std::vector<double> gains;
    const double step = rough.probe_step(irr);
    for (double s = track.s_begin(); s <= track.s_end(); s += step) {
        const double z2 = irr.jet(StageChannel::Height, s).d2 + rough.band_jet(irr, s).d2;
        const double v = ref.speed(s);
        const double a = std::abs(z2) * v * v * rally::sim::kStageIrregularityProbeMargin;
        if (a > out.worst) {
            out.worst = a;
            out.worst_s = s;
        }
        gains.push_back(rough.band_gain(s).v);
        bool in_jump = false;
        for (const rally::sim::ReferenceJump& j : ref.jumps()) {
            in_jump = in_jump || (s >= j.s_start - rally::sim::kStageBumpJumpBefore &&
                                  s <= j.s_end + rally::sim::kStageBumpJumpAfter);
        }
        if (in_jump) {
            ++out.excluded;
            continue;
        }
        const double kv = std::max(0.0, -track.pose(s).vertical_curvature);
        const double room = std::max(0.0, rally::sim::kStageCrestShare * 9.81 - kv * v * v);
        const double convex =
            std::max(0.0, -z2) * v * v * rally::sim::kStageIrregularityProbeMargin;
        if (convex - room > out.crest_excess) {
            out.crest_excess = convex - room;
            out.crest_excess_s = s;
        }
    }
    std::sort(gains.begin(), gains.end());
    out.band_gain_min = gains.front();
    out.band_gain_median = gains[gains.size() / 2];
    return out;
}

} // namespace

TEST_CASE("stage_roughness: the ripple and the band of the stages stay under the limit") {
    // Criterio 5: en la tabla del tramo, |z''|·v_ref² × 1,02 ≤ kStageVerticalAccelLimit; y la
    // cresta (revisión del plan, cambio 1): sin despegar a v_ref fuera de los saltos. lazadas no
    // tiene saltos (0 muestras fuera); sierra tiene el de s 2975 (criterio 17: sus muestras fuera,
    // como mucho las medidas, y sin exceso de cresta en las demás).
    struct Case {
        const char* name;
        const std::string* text;
        int excluded_max;
    };
    for (const Case& c : {Case{"lazadas_irregular", &irregular_text(), 0},
                          Case{"sierra", &rally::tests::sierra_stage_text(), 225}}) {
        const StageTrack track = load(*c.text);
        const LimitScan scan = scan_limits(track);
        MESSAGE(std::string(c.name), ": |z''|·v_ref² × 1,02: ", scan.worst, " m/s² en s ",
                scan.worst_s, " (límite ", rally::sim::kStageVerticalAccelLimit,
                "); cresta: exceso ", scan.crest_excess, " m/s² en s ", scan.crest_excess_s, ", ",
                scan.excluded, " muestras en saltos; ganancia de la banda: mínima ",
                scan.band_gain_min, ", mediana ", scan.band_gain_median);
        CHECK(scan.worst <= rally::sim::kStageVerticalAccelLimit);
        CHECK(scan.crest_excess == 0.0);
        CHECK(scan.excluded <= c.excluded_max);
    }
}

TEST_CASE("stage_roughness: a ripple over the new limit does not load and a large band is cut") {
    // Revisión del plan, cambio 4. (a) En un tramo de la parte B, una ondulación por encima del
    // límite no carga, con su s, lo medido y qué bajar: 0,03 m a λ 20 da |z''| ≤ 0,0030 m⁻¹ <
    // 0,0033 (sin las líneas nuevas carga, con el límite del lote 7), y en una recta de 1 km v_ref
    // pasa de 40 m/s: unos 0,003·1600 > 4,9 m/s².
    const std::string long_straight = straight_stage(1000.0);
    {
        StageTrack track;
        const StageParseResult lote7 =
            StageTrack::build(with_body(long_straight, "seed 3\nheight 0.03 20 20\n"), track);
        INFO(lote7.error);
        CHECK(lote7.ok);
    }
    StageTrack track;
    const StageParseResult r = StageTrack::build(
        with_body(long_straight, "seed 3\nheight 0.03 20 20\nbumps 0.03 0.08 4\n"), track);
    INFO(r.error);
    CHECK_FALSE(r.ok);
    CHECK(r.error.rfind("s = ", 0) == 0);
    CHECK(r.error.find("la ondulación y la banda media dan") != std::string::npos);
    CHECK(r.error.find("baja 'height' o 'band'") != std::string::npos);
    // (b) Una banda 10 veces mayor que la de lazadas_irregular carga: la ganancia baja y la suma
    // cumple el límite medido.
    std::string big = irregular_text();
    big.replace(big.find("band 0.08 8 20"), 14, "band 0.80 8 20");
    const StageTrack cut = load(big);
    const LimitScan scan = scan_limits(cut);
    MESSAGE("banda × 10: |z''|·v_ref² × 1,02 = ", scan.worst, " m/s²; ganancia mínima ",
            scan.band_gain_min, ", mediana ", scan.band_gain_median);
    CHECK(scan.worst <= rally::sim::kStageVerticalAccelLimit);
    CHECK(scan.band_gain_median < 0.5);
}

// --- Los baches ---------------------------------------------------------------------------------

TEST_CASE("stage_roughness: the bumps lie on the road, within the cap and in order") {
    const StageTrack track = load(irregular_text());
    const StageRoughness& rough = track.roughness();
    REQUIRE(rough.bumps().size() > 10);
    double previous = -1.0;
    int holes = 0;
    int in_tracks = 0;
    for (const rally::sim::StageBump& b : rough.bumps()) {
        CHECK(b.s >= previous);
        previous = b.s;
        CHECK(b.s >= 0.0);
        CHECK(b.s <= track.axis().length());
        CHECK(b.length >= rally::sim::kStageBumpLengthMin);
        CHECK(b.length <= rally::sim::kStageBumpLengthMax);
        CHECK(b.width >= rally::sim::kStageBumpWidthMin);
        CHECK(b.width <= rally::sim::kStageBumpWidthMax);
        CHECK(std::abs(b.depth) <= rally::sim::kStageBumpTravelBudget + 1e-12);
        CHECK(std::abs(b.depth) <= 0.08 * 1.5 + 1e-12);
        const rally::sim::StageRoadEdges e = track.road_edges(track.pose(b.s));
        CHECK(b.t - 0.5 * b.width >= e.center - e.half_left - 1e-9);
        CHECK(b.t + 0.5 * b.width <= e.center + e.half_right + 1e-9);
        holes += b.depth < 0.0 ? 1 : 0;
        in_tracks += std::abs(std::abs(b.t - e.center) - rally::sim::kStageRutOffset) <=
                             rally::sim::kStageBumpTrackSpread + 1e-9
                         ? 1
                         : 0;
    }
    const auto n = static_cast<int>(rough.bumps().size());
    MESSAGE(n, " baches, ", holes, " hoyos, ", in_tracks, " en una rodada");
    CHECK(holes > n / 3);
    CHECK(in_tracks > n / 2);
    // Ninguno entre los brazos de las lazadas (escala 0).
    for (const rally::sim::StageBump& b : rough.bumps()) {
        CHECK_FALSE((b.s > 640.0 && b.s < 960.0));
    }
}

TEST_CASE("stage_roughness: no bump falls in the landing zone of a jump") {
    // Revisión de la tarea, cambio 5: una recta de 600 m con una cresta de +5 % a −5 % en 10 m
    // (κ_v = 0,01: v_lim 31 m/s, el perfil libre llega a más) y 30 baches por 100 m.
    std::string stage = straight_stage(600.0);
    stage.replace(stage.find("pvi 600 0 0"), 11, "pvi 300 15 10\npvi 600 0 0");
    const StageTrack track = load(with_body(stage, "seed 9\nbumps 0.03 0.08 30\n"));
    const StageRoughness& rough = track.roughness();
    REQUIRE_FALSE(rough.reference().jumps().empty());
    const rally::sim::ReferenceJump& j = rough.reference().jumps().front();
    int near = 0;
    for (const rally::sim::StageBump& b : rough.bumps()) {
        near += b.s >= j.s_start - rally::sim::kStageBumpJumpBefore &&
                        b.s <= j.s_end + rally::sim::kStageBumpJumpAfter
                    ? 1
                    : 0;
    }
    MESSAGE("salto en s ", j.s_start, "–", j.s_end, "; ", rough.bumps().size(), " baches, ", near,
            " en su zona");
    CHECK(rough.bumps().size() > 100);
    CHECK(near == 0);
}

// --- La función de la rueda ---------------------------------------------------------------------

TEST_CASE("stage_roughness: the parts add up to the height and a query allocates nothing") {
    // Lote §2.2 y revisión del plan, cambio 5: la misma función para la física y el dibujo, con
    // sus partes; criterio 6: sin reservas y su coste por consulta.
    const StageTrack track = load(irregular_text());
    const rally::sim::TestZone noise;
    double sum = 0.0;
    int checked = 0;
    int bumps = 0;
    int ruts = 0;
    constexpr int kQueries = 200'000;
    const std::uint64_t before = rally::tests::global_new_count();
    const auto t0 = std::chrono::steady_clock::now();
    for (int i = 0; i < kQueries; ++i) {
        const double s = 1150.0 * static_cast<double>(i) / kQueries;
        const rally::sim::StagePose p = track.pose(s);
        const double t = -1.5 + 3.0 * static_cast<double>(i % 97) / 96.0;
        const double x = p.x + t * std::cos(p.heading);
        const double z = p.z + t * std::sin(p.heading);
        const rally::sim::StageReliefFrame f = rally::sim::stage_relief_frame(track, s, x, z);
        const rally::sim::StageRoughFrame rf = rally::sim::stage_rough_frame(track, f);
        const double h = rally::sim::stage_rough_height(track, rf, f.s, f.t);
        sum += h;
        if (i % 10 == 0) {
            const rally::sim::StageRoughSample parts =
                rally::sim::stage_rough_parts(track, rf, f.s, f.t);
            checked += parts.sum == h ? 1 : 0;
            bumps += parts.bump != 0.0 ? 1 : 0;
            ruts += parts.rut != 0.0 ? 1 : 0;
            CHECK(parts.ridge >= 0.0);
            CHECK(parts.rut <= 0.0);
        }
    }
    const auto t1 = std::chrono::steady_clock::now();
    CHECK(rally::tests::global_new_count() == before);
    CHECK(checked == kQueries / 10);
    CHECK(bumps > 0);
    CHECK(ruts > 0);
    CHECK(sum != 0.0);
    MESSAGE("marco del microrrelieve + marco de la parte B + una muestra: ",
            std::chrono::duration<double, std::micro>(t1 - t0).count() / kQueries, " µs");
    // Sin parte B, 0 sin mirar nada.
    const StageTrack lote7 = load(rally::tests::without_part_b(irregular_text()));
    const rally::sim::StageReliefFrame f =
        rally::sim::stage_relief_frame(lote7, 100.0, lote7.pose(100.0).x, lote7.pose(100.0).z);
    const rally::sim::StageRoughFrame rf = rally::sim::stage_rough_frame(lote7, f);
    CHECK_FALSE(rf.active);
    CHECK(rally::sim::stage_rough_height(lote7, rf, f.s, f.t) == 0.0);
}

// --- Premisa P-a: la rueda nota formas de 0,4–2 m -----------------------------------------------

namespace {

struct WheelStep {
    std::array<float, rally::sim::kWheelCount> load{};
    std::array<float, rally::sim::kWheelCount> h{};
};

// Una pasada en línea recta por `text` a `speed` desde `spawn_s`, `seconds`; la carga y la h de
// cada rueda en cada paso.
std::vector<WheelStep> straight_wheels(const std::string& text, double speed, double spawn_s,
                                       double seconds) {
    const StageTrack track = load(text);
    rally::sim::SimWorld world;
    rally::sim::WorldDesc desc;
    desc.stage_text = text;
    desc.car = true;
    desc.car_data = rally::tests::reference_car();
    desc.car_spawn = rally::sim::stage_spawn(track, spawn_s, static_cast<float>(speed));
    world.build(desc);
    world.seal();
    world.set_telemetry(true);
    rally::tests::StageDriver driver(track, speed, 100.0);
    std::vector<WheelStep> out;
    for (int i = 0; i < static_cast<int>(seconds * rally::sim::kStepsPerSecond); ++i) {
        world.step(driver.input(world.car_pose(), world.car_velocity()));
        WheelStep step;
        for (std::size_t w = 0; w < rally::sim::kWheelCount; ++w) {
            step.load[w] = world.telemetry().wheels[w].load;
            step.h[w] = world.telemetry().wheels[w].h;
        }
        out.push_back(step);
    }
    return out;
}

struct Response {
    double dh = 0.0;   // la diferencia de h en el primer paso en que pasa del umbral (m)
    double load = 0.0; // la mayor |ΔL| de esa rueda en ese paso y los 12 siguientes (N)
};

// El primer paso y rueda en que la h de las dos pasadas (mismas entradas) difiere más de
// `threshold`, y lo que responde la carga de esa rueda.
Response first_response(const std::vector<WheelStep>& a, const std::vector<WheelStep>& b,
                        double threshold) {
    Response out;
    for (std::size_t i = 0; i < a.size() && i < b.size(); ++i) {
        for (std::size_t w = 0; w < rally::sim::kWheelCount; ++w) {
            const double dh = static_cast<double>(b[i].h[w]) - a[i].h[w];
            if (std::abs(dh) < threshold) {
                continue;
            }
            out.dh = dh;
            for (std::size_t k = i; k < a.size() && k < b.size() && k <= i + 12; ++k) {
                out.load =
                    std::max(out.load, static_cast<double>(std::abs(b[k].load[w] - a[k].load[w])));
            }
            return out;
        }
    }
    return out;
}

} // namespace

TEST_CASE("stage_roughness: premise P-a, the wheel load answers a bump and the washboard") {
    // Premisa P-a (y revisión de la tarea, cambio 3): a 20 m/s, la carga de una rueda responde a
    // un bache de 0,6–2 m (5 cm) y a la tabla de lavar de 0,4 m (2 cm), frente a la misma pasada
    // sin ellos, con al menos el 50 % de k·Δh (k = 25 013 N/m delante, 38 700 detrás; el muelle
    // ve la h de la huella, Δh, en el mismo paso).
    const rally::sim::JoltRuntime runtime;
    constexpr double kStiffness = 25013.0;
    const std::string stage = straight_stage(400.0);
    const std::string base = "seed 11\nheight 0 20 60\n";
    const auto plain = straight_wheels(with_body(stage, base), 20.0, 20.0, 4.0);
    const auto bumped =
        straight_wheels(with_body(stage, base + "bumps 0.05 0.05 30\n"), 20.0, 20.0, 4.0);
    const Response bump = first_response(plain, bumped, 0.03);
    MESSAGE("bache de 5 cm a 20 m/s: Δh ", bump.dh, " m, |ΔL| ", bump.load,
            " N (k·Δh = ", kStiffness * std::abs(bump.dh), " N)");
    CHECK(std::abs(bump.dh) >= 0.03);
    CHECK(bump.load >= 0.5 * kStiffness * std::abs(bump.dh));
    // La tabla de lavar solo está en las frenadas del perfil: la de la frenada tras la meta, donde
    // v_ref baja de 24 a 0 m/s (s 605–650) y v_ref/λ queda por debajo de 60 Hz.
    const std::string board_body = base + "washboard 0.02 0.4 0.45\n";
    const auto plain_end = straight_wheels(with_body(stage, base), 20.0, 605.0, 1.5);
    const auto board = straight_wheels(with_body(stage, board_body), 20.0, 605.0, 1.5);
    const Response wash = first_response(plain_end, board, 0.004);
    MESSAGE("tabla de lavar de 0,4–0,45 m y 2 cm a 20 m/s: Δh ", wash.dh, " m, |ΔL| ", wash.load,
            " N (k·Δh = ", kStiffness * std::abs(wash.dh), " N)");
    CHECK(std::abs(wash.dh) >= 0.004);
    CHECK(wash.load >= 0.5 * kStiffness * std::abs(wash.dh));
}

// --- Recolocar encima del bache más alto (régimen de recolocar y parado) -----------------------

TEST_CASE("stage_roughness: placed over the highest bump the car settles without stop or flight") {
    // Revisión de la tarea, cambio 5: el lomo más alto bajo una rodada de lazadas_irregular;
    // stage_spawn en su s y 1 s quieto con el freno: las cuatro con contacto, sin pasar de 0,18 m
    // de compresión y asentado (|v_up| < 0,05 m/s en el último cuarto de segundo).
    const rally::sim::JoltRuntime runtime;
    const StageTrack track = load(irregular_text());
    const rally::sim::StageBump* best = nullptr;
    for (const rally::sim::StageBump& b : track.roughness().bumps()) {
        const rally::sim::StageRoadEdges e = track.road_edges(track.pose(b.s));
        const bool under_wheel = std::abs(std::abs(b.t - e.center) - rally::sim::kStageRutOffset) <=
                                 0.5 * rally::sim::kStageBumpTrackSpread;
        if (b.depth > 0.0 && under_wheel && (best == nullptr || b.depth > best->depth)) {
            best = &b;
        }
    }
    REQUIRE(best != nullptr);
    rally::sim::SimWorld world;
    rally::sim::WorldDesc desc;
    desc.stage_text = irregular_text();
    desc.car = true;
    desc.car_data = rally::tests::reference_car();
    // El eje delantero, a media batalla por delante del origen del coche, sobre el lomo.
    const double half_wheelbase =
        0.5 * static_cast<double>(rally::tests::reference_car().wheelbase);
    desc.car_spawn = rally::sim::stage_spawn(track, best->s - half_wheelbase, 0.0f);
    world.build(desc);
    world.seal();
    world.set_telemetry(true);
    rally::sim::SimInput hold;
    hold.brake = rally::sim::kAxisMax;
    double max_compression = 0.0;
    double max_h = 0.0;
    double late_vy = 0.0;
    int lost = 0;
    for (int i = 0; i < rally::sim::kStepsPerSecond; ++i) {
        world.step(hold);
        const rally::sim::CarTelemetry& t = world.telemetry();
        for (const rally::sim::WheelTelemetry& w : t.wheels) {
            max_compression = std::max(max_compression, static_cast<double>(w.compression));
            lost += w.contact == 0 ? 1 : 0;
        }
        if (i >= 3 * rally::sim::kStepsPerSecond / 4) {
            late_vy = std::max(late_vy, static_cast<double>(std::abs(t.vy)));
        }
    }
    // Lo que da el bache bajo cada rueda al final (las roderas, debajo, también bajan h).
    const rally::sim::BodyPose pose = world.car_pose();
    const double yaw = -rally::tests::car_heading(pose);
    max_h = 0.0;
    for (int k = 0; k < rally::sim::kWheelCount; ++k) {
        const rally::sim::SimWorld::WheelPose wp = world.car_wheel(k);
        const double wx = pose.x + wp.attach_x * std::cos(yaw) + wp.attach_z * std::sin(yaw);
        const double wz = pose.z - wp.attach_x * std::sin(yaw) + wp.attach_z * std::cos(yaw);
        const rally::sim::StageReliefFrame f =
            rally::sim::stage_relief_frame(track, world.stage_run()->s, wx, wz);
        const rally::sim::StageRoughFrame rf = rally::sim::stage_rough_frame(track, f);
        max_h = std::max(max_h, rally::sim::stage_rough_parts(track, rf, f.s, f.t).bump);
    }
    MESSAGE("lomo de ", best->depth, " m en s ", best->s, ": bache bajo una rueda ", max_h,
            " m, compresión máxima ", max_compression, " m, |v_y| en el último cuarto ", late_vy,
            " m/s, pasos-rueda sin contacto ", lost);
    CHECK(max_h >= 0.5 * best->depth);
    CHECK(lost == 0);
    CHECK(max_compression < 0.18);
    CHECK(late_vy < 0.05);
}

// --- Criterios 1 y 2 en el mundo (pasadas enteras: solo en Release, revisión, cambio 13) --------

#ifdef NDEBUG

namespace {

// La pasada guionizada va a este factor de v_ref (revisión de la tarea, cambio 6). Con 0,9 el
// conductor de test completa los dos tramos con la parte B en la carretera; sin la capa, en
// lazadas se sale (por eso la U se compara con lazadas, no se exige que complete).
constexpr double kReferenceFactor = 0.9;
constexpr double kCompressionLimit = 0.20 - 0.02; // recorrido − margen (m)

// Una zona de vibración: [s0, s1), lo que se comprueba y los topes de las ventanas (criterio 17:
// cuántas como poco, cuántas fuera como mucho y su peor |ay| e impact).
// manejo-1 (lote 10, parte 4): con las barras con la rigidez del archivo, en sierra sale una
// ventana más fuera en tres zonas (grava s 0–1580, 4 → 5; grava s 2160–3150, 2 → 3; asfalto en
// mal estado, 1 → 2; con las barras de antes y las partes 1 y 3, en el tope), con su peor |ay| e
// impact dentro de los topes y las medianas en la banda. Los topes suben en uno; aviso de
// manejo-1 para el consultor.
struct Zone {
    const char* name;
    double s0, s1;
    bool checked; // la mediana en [1,5, 3] m/s² (grava); si no, se informa
    int min_windows;
    int max_excluded;
};

struct StageCase {
    const char* name;
    const std::string* text;
    std::vector<Zone> zones;
    double excluded_ay; // peor |ay| (m/s²) y peor impact (m/s) de las ventanas fuera, como mucho
    double excluded_impact;
    int jump_steps_max; // pasos en las zonas de los saltos (criterio 2), como mucho
};

std::vector<StageCase> stage_cases() {
    return {
        {"lazadas_irregular",
         &irregular_text(),
         {{"grava (s 0–640)", 0.0, 640.0, true, 30, 1},
          {"mal estado (s 1040–1400)", 1040.0, 1400.0, false, 10, 0}},
         5.5,
         0.07,
         0},
        {"sierra",
         &rally::tests::sierra_stage_text(),
         {{"grava (s 0–1580)", 0.0, 1580.0, true, 70, 5},
          {"tierra (s 1580–2160)", 1580.0, 2160.0, false, 24, 1},
          {"grava (s 2160–3150)", 2160.0, 3150.0, true, 48, 3},
          {"asfalto en mal estado (s 3150–4080)", 3150.0, 4080.0, false, 36, 2}},
         10.0,
         0.07,
         820},
    };
}

} // namespace

TEST_CASE("stage_roughness: criterion 1, the body vibration of the stages at v_ref") {
    // Criterio 1 (método del consultor, vibration.h): en la pasada guionizada a 0,9·v_ref, la
    // mediana de las ventanas de cada zona de grava entre 1,5 y 3 m/s². La tierra y el mal estado
    // (3–5 m/s² pedidos) se informan: con a_v = 0,5 g la banda no puede dar más donde v_ref es alta
    // (aviso del informe). Sin la capa (U), lazadas_irregular es lazadas bit a bit; la capa sin
    // las líneas nuevas y el conductor de test se informan en la misma ejecución.
    const rally::sim::JoltRuntime runtime;
    for (const StageCase& c : stage_cases()) {
        const std::string& text = *c.text;
        const std::string lote_text = rally::tests::without_part_b(text);
        const StageTrack track = load(text);
        const StageTrack lote = load(lote_text);
        const rally::tests::Pass b =
            rally::tests::drive_pass(text, track, true, 0.0, 0.0, kReferenceFactor, 400, 245.0);
        const rally::tests::Pass a =
            rally::tests::drive_pass(lote_text, lote, true, 0.0, 0.0, kReferenceFactor, 400, 245.0);
        const rally::tests::Pass d =
            rally::tests::drive_pass(text, track, false, 60.0 / 3.6, 2.5, 1.0, 600, 245.0);
        CHECK(b.always_on_road);
        CHECK(b.run.finish_step > b.run.start_step);
        CHECK(b.run.resets == 0);
        for (const Zone& z : c.zones) {
            const rally::tests::Vibration vb = rally::tests::vibration(b, z.s0, z.s1);
            const rally::tests::Vibration va = rally::tests::vibration(a, z.s0, z.s1);
            const rally::tests::Vibration vd = rally::tests::vibration(d, z.s0, z.s1);
            MESSAGE(std::string(c.name), ", ", std::string(z.name), ": a 0,9·v_ref ", vb.median,
                    " m/s² (", vb.windows, " ventanas, ", vb.excluded, " fuera: |ay| ",
                    vb.excluded_worst_ay, ", impact ", vb.excluded_worst_impact,
                    "); sin las líneas nuevas ", va.median, "; conductor de test ", vd.median);
            CHECK(vb.windows >= z.min_windows);
            CHECK(vb.excluded <= z.max_excluded);
            CHECK(vb.excluded_worst_ay <= c.excluded_ay);
            CHECK(vb.excluded_worst_impact <= c.excluded_impact);
            CHECK(vb.median > va.median);
            if (z.checked) {
                CHECK(vb.median >= 1.5);
                CHECK(vb.median <= 3.0);
            }
        }
    }
    // La U da lazadas: la misma vibración, bit a bit.
    const std::string flat_text = rally::sim::stage_text_without_irregularity(irregular_text());
    const rally::tests::Pass u = rally::tests::drive_pass(flat_text, load(flat_text), true, 0.0,
                                                          0.0, kReferenceFactor, 400, 245.0);
    const rally::tests::Pass l = rally::tests::drive_pass(
        rally::tests::lazadas_stage_text(), load(rally::tests::lazadas_stage_text()), true, 0.0,
        0.0, kReferenceFactor, 400, 245.0);
    const rally::tests::Vibration vu = rally::tests::vibration(u, 0.0, 640.0);
    const rally::tests::Vibration vl = rally::tests::vibration(l, 0.0, 640.0);
    MESSAGE("sin capa (U), grava: ", vu.median, " m/s² (lazadas: ", vl.median, ")");
    CHECK(vu.median == vl.median);
    CHECK(vu.windows == vl.windows);
}

TEST_CASE("stage_roughness: criterion 2, no false flights and no bump stop on the stages") {
    // Criterio 2, con el conductor de test (60 km/h) y en la pasada a 0,9·v_ref: fuera de los
    // saltos (lazadas no tiene; sierra, el de s 2975, con sus pasos contados), nunca dos ruedas en
    // el aire (contact = 0) más de 0,1 s (24 pasos) seguidos; con «sin carga» (contact = 0 o
    // load ≤ 0; revisión de la tarea, cambio 4), la capa no alarga más de 0,1 s el episodio más
    // largo de dos ruedas de la misma pasada sin ella (en las horquillas el coche queda sobre una
    // diagonal también sin la capa: 329 pasos en lazadas con el conductor de test). Sobre un bache,
    // la compresión no pasa de 0,18 m (recorrido 0,20 − margen 0,02).
    const rally::sim::JoltRuntime runtime;
    for (const StageCase& c : stage_cases()) {
        const std::string& text = *c.text;
        const std::string flat_text = rally::sim::stage_text_without_irregularity(text);
        const StageTrack track = load(text);
        const StageTrack flat = load(flat_text);
        const std::vector<rally::sim::ReferenceJump> jumps =
            rally::sim::ReferenceSpeedProfile::build(track.axis()).jumps();
        for (const bool reference : {false, true}) {
            const auto pass = [&](const std::string& t, const StageTrack& k) {
                return rally::tests::drive_pass(t, k, reference, 60.0 / 3.6, 2.5, kReferenceFactor,
                                                600, 245.0);
            };
            const rally::tests::Flights fb = rally::tests::flights(pass(text, track), jumps);
            const rally::tests::Flights fu = rally::tests::flights(pass(flat_text, flat), jumps);
            MESSAGE(std::string(c.name), ", ",
                    std::string(reference ? "a 0,9·v_ref" : "conductor de test"),
                    ": dos ruedas en el aire ", fb.longest, " pasos (s ", fb.longest_s,
                    "; sin capa ", fu.longest, "), sin carga ", fb.longest_unloaded, " (s ",
                    fb.longest_unloaded_s, "; sin capa ", fu.longest_unloaded,
                    "); compresión sobre un bache ", fb.bump_compression, " m (s ",
                    fb.bump_compression_s, "), en toda la pasada ", fb.max_compression, " m (s ",
                    fb.max_compression_s, "; sin capa ", fu.max_compression, "); ", fb.excluded,
                    " pasos en saltos");
            CHECK(fb.excluded <= c.jump_steps_max);
            CHECK(fb.longest <= 24);
            CHECK(fb.longest_unloaded <= fu.longest_unloaded + 24);
            CHECK(fb.bump_compression > 0.0);
            CHECK(fb.bump_compression < kCompressionLimit);
        }
    }
}

#endif
