#include "gen/geometry_validator.h"
#include "sim/pcg32.h"
#include "sim/rmath.h"
#include "sim/stage_axis.h"
#include "sim/stage_track.h"
#include "stage_driver.h"

#include <doctest/doctest.h>

#include <cstddef>
#include <string>
#include <vector>

// La capa 1 del validador (tarea validador-geometria, lote 12; src/gen/geometry_validator.h):
// lazadas y sierra con los límites por defecto, un sintético por fallo con su s esperada, las
// premisas de la respuesta del consultor (la capa 1 rechaza lo que StageTrack::build no carga por
// la planta, y nada más) y el determinismo. El coste (criterio 4) lo mide rally_gen_measure.

using rally::gen::GeometryFailure;
using rally::gen::GeometryFailureKind;
using rally::gen::GeometryReport;
using rally::gen::validate_geometry;
using rally::sim::StageAxis;
using rally::sim::StageTrack;
using rally::tests::stage_number;

namespace {

constexpr double kPi = 3.14159265358979323846;

// Un tramo del formato 1 con la planta `plan` (líneas del .stage) de longitud `length`, semiancho 3
// (núcleo 4) y llano, salvo que se den el alzado o el peralte (cuerpos de sus secciones).
std::string stage_text(const std::string& plan, double length, const std::string& profile = {},
                       const std::string& bank = "bank 0 0\n") {
    const std::string pvi =
        profile.empty() ? "pvi 0 0 0\npvi " + stage_number(length) + " 0 0\n" : profile;
    return "format = 1\nname = Sintético (validador)\nstart_x = 0\nstart_z = 0\n"
           "start_heading_deg = 0\nstart_height = 0\n[plan]\n" +
           plan + "[profile]\n" + pvi + "[bank]\n" + bank +
           "[width]\nwidth 0 3 3\n[surface]\nsurface 0 gravel\n";
}

StageAxis parse_axis(const std::string& text) {
    StageAxis axis;
    const rally::sim::StageParseResult parsed = StageAxis::parse(text, axis);
    REQUIRE_MESSAGE(parsed.ok, parsed.error);
    return axis;
}

GeometryReport validate_text(const std::string& text) {
    return validate_geometry(parse_axis(text));
}

std::size_t count_kind(const GeometryReport& report, GeometryFailureKind kind) {
    std::size_t n = 0;
    for (const GeometryFailure& f : report.failures) {
        n += f.kind == kind ? 1 : 0;
    }
    return n;
}

void print_failures(const GeometryReport& report) {
    for (const GeometryFailure& f : report.failures) {
        MESSAGE(std::string(rally::gen::geometry_failure_name(f.kind))
                << " s " << f.s_begin << "–" << f.s_end << " otra " << f.other_begin << "–"
                << f.other_end << " valor " << f.value << " límite " << f.limit);
    }
}

// Horquilla que se cierra (criterio 3 y premisas): recta de 100 m al norte, horquilla a derechas
// de R 10 (180°, R − núcleo = 6: lejos del pliegue), una S de dos arcos de R 50 que acerca el
// brazo de vuelta `20 − (8 + gap)` m al primero y una recta de 80 m paralela a él, con `gap` m
// entre arcenes. Con `rise` > 0, el brazo de vuelta sube `rise` m entre la horquilla y la recta.
struct ClosingHairpin {
    std::string text;
    double straight_begin = 0.0; // s del inicio de la recta paralela
    double parallel_z = 0.0;     // −z del inicio de la recta paralela (s del primer brazo enfrente)
    double length = 0.0;
};

ClosingHairpin closing_hairpin(double gap, double rise = 0.0) {
    const double shift = 20.0 - (8.0 + gap);
    const double theta = rmath::acos(1.0 - shift / (2.0 * 50.0));
    const double hairpin = 10.0 * kPi;
    const double s_arc = 50.0 * theta;
    ClosingHairpin out;
    out.straight_begin = 100.0 + hairpin + 2.0 * s_arc;
    out.parallel_z = 100.0 - 2.0 * 50.0 * rmath::sin(theta);
    out.length = out.straight_begin + 80.0;
    const std::string plan = "straight 100\narc " + stage_number(hairpin) + " 10\narc " +
                             stage_number(s_arc) + " 50\narc " + stage_number(s_arc) +
                             " -50\nstraight 80\n";
    std::string profile;
    if (rise > 0.0) {
        profile = "pvi 0 0 0\npvi 100 0 20\npvi " + stage_number(out.straight_begin) + " " +
                  stage_number(rise) + " 20\npvi " + stage_number(out.length) + " " +
                  stage_number(rise) + " 0\n";
    }
    out.text = stage_text(plan, out.length, profile);
    return out;
}

bool track_loads(const std::string& text, std::string& error) {
    StageTrack track;
    const rally::sim::StageParseResult r = StageTrack::build(text, track);
    error = r.error;
    return r.ok;
}

// La s del error «s = …: …» de StageTrack::build cae en el intervalo del fallo de la capa 1 (en
// cualquiera de sus dos partes), con medio metro de muestreo.
bool build_error_inside(const std::string& error, const GeometryFailure& f,
                        double tolerance = 0.5) {
    if (error.rfind("s = ", 0) != 0) {
        return false;
    }
    const std::size_t colon = error.find(':');
    const double s = std::stod(error.substr(4, colon - 4));
    const auto inside = [s, tolerance](double a, double b) {
        return s >= a - tolerance && s <= b + tolerance;
    };
    return inside(f.s_begin, f.s_end) || (f.paired && inside(f.other_begin, f.other_end));
}
} // namespace

TEST_CASE("geometry_validator: lazadas passes, with the arm gap and the vertical radii") {
    const GeometryReport r = validate_text(rally::tests::lazadas_stage_text());
    print_failures(r);
    CHECK(r.ok());
    const rally::gen::GeometryStats& st = r.stats;
    MESSAGE("hueco mínimo " << st.min_gap << " m en s " << st.min_gap_s << " / "
                            << st.min_gap_other_s << " (eje a eje " << st.min_gap_axis_distance
                            << "); eje a eje mínimo " << st.min_axis_distance << " en s "
                            << st.min_axis_s << " / " << st.min_axis_other_s);
    // Criterio 2 (respuesta del consultor y revisión del plan, cambio 6): el hueco mínimo entre
    // arcenes, 5,828 m, entre el brazo 1 (donde el semiancho aún baja de 3,0 a 2,6) y el final de
    // la horquilla 2 (su clotoide de salida, 828,85–838,85).
    CHECK(rmath::abs(st.min_gap - 5.83) <= 0.02);
    CHECK(st.min_gap_s >= 655.0);
    CHECK(st.min_gap_s <= 662.0);
    CHECK(st.min_gap_other_s >= 828.0);
    CHECK(st.min_gap_other_s <= 833.0);
    // El muro de la banda (B1, cambio 1): con 13,3 m de desnivel entre las cabezas, el par que
    // manda pide 3 + 13,29/tan 80° = 5,34 m.
    const double half_run = 0.5 * st.min_slack_gap - rally::sim::kStageDitchWidth;
    MESSAGE("holgura mínima " << st.min_slack << " m en s " << st.min_slack_s << " / "
                              << st.min_slack_other_s << ": hueco " << st.min_slack_gap
                              << ", exigido " << st.min_slack_required << ", desnivel "
                              << st.min_slack_rise << " m, muro equivalente "
                              << rmath::atan(0.5 * st.min_slack_rise / half_run) * 180.0 / kPi
                              << " grados");
    CHECK(rmath::abs(st.min_slack_required - 5.34) <= 0.05);
    CHECK(st.min_slack_s >= 655.0);
    CHECK(st.min_slack_s <= 662.0);
    CHECK(st.min_slack_other_s >= 828.0);
    CHECK(st.min_slack_other_s <= 834.0);
    // P2: el muestreo de 0,5 m da el eje a eje de los brazos.
    CHECK(rmath::abs(st.min_axis_distance - 13.35) <= 0.05);
    // P1: los radios verticales salen de pose() como L/|Δg| del archivo.
    CHECK(st.min_crest_radius == doctest::Approx(40.0 / 0.11)); // PIV 900: +8 % → −3 %
    CHECK(st.min_sag_radius == doctest::Approx(400.0));         // PIV 660: −2 % → +8 %
    CHECK(st.max_grade == doctest::Approx(0.08));
    CHECK(st.max_turn < 2.0 * kPi);
}

TEST_CASE("geometry_validator: sierra fails only the jump crest") {
    const GeometryReport r = validate_text(rally::tests::sierra_stage_text());
    print_failures(r);
    REQUIRE(r.failures.size() == 1);
    const GeometryFailure& f = r.failures[0];
    CHECK(f.kind == GeometryFailureKind::CrestRadius);
    CHECK(f.s_begin == doctest::Approx(2971.5));
    CHECK(f.s_end == doctest::Approx(2978.5));
    CHECK(f.value == doctest::Approx(70.0).epsilon(0.5 / 70.0));
    CHECK(f.limit == 150.0);
    CHECK(rmath::abs(r.stats.min_sag_radius - 363.6) <= 0.1); // PIV 1690
    CHECK(r.stats.max_grade == doctest::Approx(0.12));
    MESSAGE("sierra: hueco mínimo " << r.stats.min_gap << " m, peralte "
                                    << r.stats.max_bank_rate_change * 100.0 << " %/m");
}

TEST_CASE("geometry_validator: a crossing loop is a self-intersection at its crossing") {
    // Lazo α: recta de 100 m al norte, arco de R 30 a derechas de 270° y recta de 150 m al oeste,
    // que cruza la primera en s = 70 (100 − R) y s = 100 + 45π + 30.
    const double arc = 30.0 * 1.5 * kPi;
    const GeometryReport r = validate_text(
        stage_text("straight 100\narc " + stage_number(arc) + " 30\nstraight 150\n", 250.0 + arc));
    print_failures(r);
    REQUIRE(r.failures.size() == 1);
    const GeometryFailure& f = r.failures[0];
    CHECK(f.kind == GeometryFailureKind::SelfIntersection);
    CHECK(f.paired);
    CHECK(f.value < 0.0);
    CHECK(f.s_begin <= 70.0);
    CHECK(f.s_end >= 70.0);
    CHECK(f.other_begin <= 130.0 + arc);
    CHECK(f.other_end >= 130.0 + arc);
    CHECK(f.s == doctest::Approx(70.0).epsilon(1.0 / 70.0));
    CHECK(f.other_s == doctest::Approx(130.0 + arc).epsilon(1.0 / 271.0));
}

TEST_CASE("geometry_validator: the runoff crossing the stage is a self-intersection") {
    // Recta de 100 m, arco de R 20 de 270° y 5 m: la frenada (250 m al oeste) cruza la primera
    // recta en s = 80, a 15 m del final.
    const double arc = 20.0 * 1.5 * kPi;
    const double length = 105.0 + arc;
    const GeometryReport r = validate_text(
        stage_text("straight 100\narc " + stage_number(arc) + " 20\nstraight 5\n", length));
    print_failures(r);
    REQUIRE(r.failures.size() == 1);
    const GeometryFailure& f = r.failures[0];
    CHECK(f.kind == GeometryFailureKind::SelfIntersection);
    CHECK(f.s == doctest::Approx(80.0).epsilon(1.0 / 80.0));
    CHECK(f.other_s == doctest::Approx(length + 15.0).epsilon(1.0 / 214.0));
    CHECK(f.other_s > length);
}

TEST_CASE("geometry_validator: a closing hairpin fails the separation along its parallel arms") {
    const ClosingHairpin h = closing_hairpin(3.0);
    const GeometryReport r = validate_text(h.text);
    print_failures(r);
    REQUIRE(r.failures.size() == 1);
    const GeometryFailure& f = r.failures[0];
    CHECK(f.kind == GeometryFailureKind::Separation);
    CHECK(f.value == doctest::Approx(3.0).epsilon(0.02 / 3.0));
    CHECK(f.limit == doctest::Approx(3.11)); // 3,1 m de la banda y 1 cm de margen de muestreo
    // El primer brazo, desde la entrada hasta enfrente del inicio de la recta paralela (más los
    // metros del final de la S, donde aún falta hueco).
    CHECK(f.s_begin == doctest::Approx(-20.0));
    CHECK(f.s_end >= h.parallel_z);
    CHECK(f.s_end <= h.parallel_z + 5.0);
    // La otra parte: la recta paralela y la frenada hasta enfrente de la entrada.
    CHECK(f.other_begin <= h.straight_begin);
    CHECK(f.other_begin >= h.straight_begin - 5.0);
    // Hasta enfrente del inicio de la entrada (s = −20) y 1,6 m más: desde ese extremo, el hueco
    // en diagonal sigue por debajo de 3,11 m hasta √(11,11² − 11²) = 1,56 m más allá.
    CHECK(f.other_end >= h.straight_begin + h.parallel_z + 20.0);
    CHECK(f.other_end <= h.straight_begin + h.parallel_z + 20.0 + 1.6);
}

TEST_CASE("geometry_validator: min_gap is what StageTrack::build loads (premise 1)") {
    // Hueco de 3,2 m: carga y pasa. De 3,0 m: no cargan ni la banda ni la capa 1, en la misma s.
    std::string error;
    const ClosingHairpin above = closing_hairpin(3.2);
    CHECK(track_loads(above.text, error));
    CHECK(validate_text(above.text).ok());
    const ClosingHairpin below = closing_hairpin(3.0);
    CHECK_FALSE(track_loads(below.text, error));
    MESSAGE("build con 3,0 m: " << error);
    const GeometryReport r = validate_text(below.text);
    REQUIRE(r.failures.size() == 1);
    CHECK(build_error_inside(error, r.failures[0]));
}

TEST_CASE("geometry_validator: a gap just under min_gap is one failure, not fragments") {
    // Hueco de 3,09 m: la franja que falla es fina (cambio 9 de la revisión del plan).
    const GeometryReport r = validate_text(closing_hairpin(3.09).text);
    print_failures(r);
    REQUIRE(r.failures.size() == 1);
    CHECK(r.failures[0].kind == GeometryFailureKind::Separation);
    CHECK(r.failures[0].value == doctest::Approx(3.09).epsilon(0.02 / 3.09));
}

namespace {

// Horquilla de arcos enfrentados (nota de Codex al consultor, respuesta 2 del consultor al lote 12,
// §2.4): recta de 100 m al norte, arco a izquierdas de largo q y radio r, recta de largo
// `straight`, la horquilla a derechas de R que gira π + 2α (α = q/(2r)), la misma recta, el mismo
// arco y recta de 100 m. Los dos arcos de r se miran por fuera: el hueco mínimo cae entre sus
// puntos medios, y entre muestras de los dos. Con `knot`, un nudo de peralte 0 en la mitad del
// primero alinea una muestra con ese mínimo sin mover la carretera.
struct FacingArcs {
    std::string text;
    double radius = 0.0;    // R de la horquilla
    double hairpin = 0.0;   // largo de la horquilla
    double mid_first = 0.0; // s de la mitad de cada arco de r
    double mid_second = 0.0;
    double small = 0.0; // r
};

FacingArcs facing_arcs(double gap, bool knot, double small = 6.0, double q = 3.5,
                       double straight = 40.0) {
    // El brazo se acerca x al otro en el arco de r y la recta; la cuerda de la horquilla es
    // 2·R·cos α (respuesta 2 del consultor, §2.4).
    const double alpha = q / (2.0 * small);
    const double x = small * (1.0 - rmath::cos(alpha)) + straight * rmath::sin(alpha);
    FacingArcs f;
    f.small = small;
    f.radius = (gap + 8.0 + 2.0 * x) / (2.0 * rmath::cos(alpha));
    f.hairpin = f.radius * (kPi + 2.0 * alpha);
    f.mid_first = 100.0 + 0.5 * q;
    f.mid_second = 100.0 + 1.5 * q + 2.0 * straight + f.hairpin;
    const double length = 200.0 + 2.0 * q + 2.0 * straight + f.hairpin;
    const std::string small_arc = "arc " + stage_number(q) + " " + stage_number(-small) + "\n";
    const std::string run = "straight " + stage_number(straight) + "\n";
    const std::string plan = "straight 100\n" + small_arc + run + "arc " + stage_number(f.hairpin) +
                             " " + stage_number(f.radius) + "\n" + run + small_arc +
                             "straight 100\n";
    const std::string bank =
        knot ? "bank 0 0\nbank " + stage_number(f.mid_first) + " 0\n" : "bank 0 0\n";
    f.text = stage_text(plan, length, {}, bank);
    return f;
}

// El hueco verdadero entre los arcenes de los dos arcos de r: la distancia entre sus centros (en la
// pose de la mitad de cada uno, a la izquierda) menos los dos radios y los dos núcleos de 4 m.
double facing_gap(const StageAxis& axis, const FacingArcs& f) {
    const auto centre = [&](double s, double& x, double& z) {
        const rally::sim::StagePose p = axis.pose(s);
        x = p.x - f.small * rmath::cos(p.heading);
        z = p.z - f.small * rmath::sin(p.heading);
    };
    double x1 = 0.0;
    double z1 = 0.0;
    double x2 = 0.0;
    double z2 = 0.0;
    centre(f.mid_first, x1, z1);
    centre(f.mid_second, x2, z2);
    return rmath::sqrt((x2 - x1) * (x2 - x1) + (z2 - z1) * (z2 - z1)) - 2.0 * f.small - 8.0;
}

// La recta de facing_arcs que da una horquilla de R `radius` (la fórmula de R, despejada); < 0 si
// no cabe.
double facing_straight(double gap, double radius, double small, double q) {
    const double alpha = q / (2.0 * small);
    const double x = 0.5 * (2.0 * radius * rmath::cos(alpha) - gap - 8.0);
    return (x - small * (1.0 - rmath::cos(alpha))) / rmath::sin(alpha);
}

} // namespace

TEST_CASE("geometry_validator: a hairpin of R 14.4 with closed arms loads (weld retry)") {
    // R − núcleo = 10,4 m: el centro de la horquilla queda más allá de kStageBandMeet (10 m) y los
    // brazos se cierran, así que la banda del interior es «enfrentada» y llega al centro. Al primer
    // intento cada sección pone allí su propio vértice y sale un triángulo sin área; el segundo
    // intento de la banda, que suelda esos finales (respuesta 3 del consultor, §2), la carga.
    const double straight = facing_straight(3.15, 14.4, 6.0, 3.5);
    REQUIRE(straight > 0.0);
    const FacingArcs f = facing_arcs(3.15, false, 6.0, 3.5, straight);
    CHECK(f.radius == doctest::Approx(14.4));
    const StageAxis axis = parse_axis(f.text);
    CHECK(facing_gap(axis, f) == doctest::Approx(3.15).epsilon(1.0e-6));
    std::string error;
    CHECK_MESSAGE(track_loads(f.text, error), error);
    const GeometryReport r = validate_geometry(axis);
    print_failures(r);
    CHECK(r.ok());
}

TEST_CASE("geometry_validator: no facing-arcs hairpin passes layer 1 and fails to load (sweep)") {
    // Respuesta 2 del consultor, §2.6: horquillas de arcos enfrentados con hueco verdadero de 3,05
    // a 3,20 m, R de 9 a 26 m (¼ en 14–14,8 m, la franja que carga el segundo intento de la banda,
    // respuesta 3, §2), r de 6 a 12 m y q de 2 a 6 m, y el nudo de peralte en las impares. Ninguna
    // puede pasar la capa 1 y no cargar, y con 3,10 m o más build() las carga todas. Al revés (la
    // capa 1 rechaza lo que carga, entre 3,085 y 3,11 m) se cuenta y se informa. En Debug, 30.
#ifdef NDEBUG
    constexpr int kCases = 300;
#else
    constexpr int kCases = 30;
#endif
    rally::sim::Pcg32 rng(0x5eed'2026'1222ull, 12);
    const auto uniform = [&rng](double lo, double hi) {
        return lo + (hi - lo) * (static_cast<double>(rng.next_u32()) / 4294967296.0);
    };
    int in_band = 0;
    int false_accepts = 0;
    int rejected_wide = 0;
    int false_rejects = 0;
    int both_reject = 0;
    double worst_over = 0.0; // lo que más mide la capa 1 de más (m)
    for (int k = 0; k < kCases;) {
        const bool band = k % 4 == 0;
        const bool knot = k % 2 == 1;
        const double gap = uniform(3.05, 3.20);
        const double radius = band ? uniform(14.0, 14.8) : uniform(9.0, 26.0);
        const double small = uniform(6.0, 12.0);
        const double q = uniform(2.0, 6.0);
        const double straight = facing_straight(gap, radius, small, q);
        const double alpha = q / (2.0 * small);
        // Los dos arcos de r, a más de 55 m de s: la capa 1 no mira |Δs| ≤ 50 (límite conocido).
        if (straight < 0.0 || q + 2.0 * straight + radius * (kPi + 2.0 * alpha) < 55.0) {
            continue;
        }
        ++k;
        in_band += radius >= 14.0 && radius <= 14.8 ? 1 : 0;
        const FacingArcs f = facing_arcs(gap, knot, small, q, straight);
        const StageAxis axis = parse_axis(f.text);
        const double real = facing_gap(axis, f);
        const GeometryReport r = validate_geometry(axis);
        std::string error;
        const bool loads = track_loads(f.text, error);
        worst_over = rmath::max(worst_over, r.stats.min_gap - real);
        if (r.ok() && !loads) {
            ++false_accepts;
            MESSAGE("la capa 1 acepta y build() no carga: R "
                    << radius << ", r " << small << ", q " << q << ", hueco " << real << ", nudo "
                    << knot << ": " << error);
        }
        if (!loads && real >= 3.10) {
            ++rejected_wide;
            MESSAGE("build() no carga " << real << " m: R " << radius << ": " << error);
        }
        false_rejects += !r.ok() && loads ? 1 : 0;
        both_reject += !r.ok() && !loads ? 1 : 0;
    }
    MESSAGE(kCases << " horquillas (" << in_band << " de R 14–14,8): " << false_accepts
                   << " aceptadas por la capa 1 que no cargan, " << false_rejects
                   << " rechazadas por la capa 1 que cargan, " << both_reject
                   << " rechazadas por las dos; la capa 1 mide como mucho " << worst_over * 1000.0
                   << " mm de más");
    CHECK(false_accepts == 0);
    CHECK(rejected_wide == 0);
    CHECK(worst_over < rally::gen::kSampleMargin);
    if constexpr (kCases >= 300) {
        CHECK(in_band >= 50);
    }
}

TEST_CASE("geometry_validator: facing arcs 1 mm under the band fail with and without a knot") {
    // Hueco verdadero de 3,099 m (1 mm bajo los 3,1 m de la banda): sin el nudo, C15 lo mide
    // 3,106 m; con el margen de muestreo (min_gap 3,11 m) la capa 1 lo rechaza igual con y sin él.
    const FacingArcs under = facing_arcs(3.099, false);
    CHECK(under.radius == doctest::Approx(18.0679).epsilon(1.0e-4 / 18.0));
    CHECK(under.hairpin == doctest::Approx(67.3017).epsilon(1.0e-4 / 67.0));
    for (const bool knot : {false, true}) {
        const FacingArcs f = facing_arcs(3.099, knot);
        const StageAxis axis = parse_axis(f.text);
        CHECK(facing_gap(axis, f) == doctest::Approx(3.099).epsilon(1.0e-6));
        const GeometryReport r = validate_geometry(axis);
        std::string error;
        const bool loads = track_loads(f.text, error);
        MESSAGE("3,099 m, nudo " << knot << ": capa 1 mide " << r.stats.min_gap << " m en s "
                                 << r.stats.min_gap_s << " / " << r.stats.min_gap_other_s
                                 << "; build: " << (loads ? "carga" : error));
        CHECK_FALSE(loads);
        CHECK(error.find("talud") != std::string::npos);
        CHECK(count_kind(r, GeometryFailureKind::Separation) == 1);
        CHECK(r.failures.size() == 1);
    }
    // Con 3,13 m cargan y pasan los dos.
    for (const bool knot : {false, true}) {
        const FacingArcs f = facing_arcs(3.13, knot);
        const StageAxis axis = parse_axis(f.text);
        CHECK(facing_gap(axis, f) == doctest::Approx(3.13).epsilon(1.0e-6));
        const GeometryReport r = validate_geometry(axis);
        print_failures(r);
        std::string error;
        CHECK_MESSAGE(track_loads(f.text, error), error);
        CHECK(r.ok());
    }
}

TEST_CASE("geometry_validator: the wall slope raises the gap with the rise (premise B)") {
    // Hueco de 4,0 m con el brazo de vuelta 5 y 7 m más alto (una rampa del 6,8 y del 9,5 %): la
    // banda pide 3 + Δh / tan 80°, 3,88 y 4,23 m.
    std::string error;
    const ClosingHairpin low = closing_hairpin(4.0, 5.0);
    CHECK(track_loads(low.text, error));
    const GeometryReport low_report = validate_text(low.text);
    print_failures(low_report);
    CHECK(low_report.ok());
    const ClosingHairpin high = closing_hairpin(4.0, 7.0);
    CHECK_FALSE(track_loads(high.text, error));
    MESSAGE("build con 7 m: " << error);
    const GeometryReport high_report = validate_text(high.text);
    print_failures(high_report);
    REQUIRE(high_report.failures.size() == 1);
    const GeometryFailure& f = high_report.failures[0];
    CHECK(f.kind == GeometryFailureKind::Separation);
    CHECK(f.value == doctest::Approx(4.0).epsilon(0.02 / 4.0));
    CHECK(f.limit == doctest::Approx(3.0 + 7.0 / rally::sim::kStageWallMaxSlope).epsilon(0.01));
    CHECK(build_error_inside(error, f));
}

namespace {

// Curva de giro `turn` (90° por defecto) y R `radius` con núcleo 4 entre dos rectas de 50 m, con
// pendiente constante `grade` y, si `spiral` > 0, clotoides de ese largo a cada lado del arco.
std::string corner(double radius, double grade = 0.0, double spiral = 0.0,
                   double turn = 0.5 * kPi) {
    const double arc = radius * turn - spiral;
    const double length = 100.0 + arc + 2.0 * spiral;
    const std::string r = stage_number(radius);
    std::string plan = "straight 50\n";
    if (spiral > 0.0) {
        plan += "spiral " + stage_number(spiral) + " inf " + r + "\n";
    }
    plan += "arc " + stage_number(arc) + " " + r + "\n";
    if (spiral > 0.0) {
        plan += "spiral " + stage_number(spiral) + " " + r + " inf\n";
    }
    plan += "straight 50\n";
    std::string profile;
    if (grade != 0.0) {
        profile =
            "pvi 0 0 0\npvi " + stage_number(length) + " " + stage_number(grade * length) + " 0\n";
    }
    return stage_text(plan, length, profile);
}

} // namespace

TEST_CASE("geometry_validator: the fold margin is what StageTrack::build loads") {
    // Llano: R − núcleo de 1,6 m carga; de 1,5 m, la cuneta y el talud no caben.
    std::string error;
    CHECK(track_loads(corner(5.6), error));
    CHECK(validate_text(corner(5.6)).ok());
    CHECK_FALSE(track_loads(corner(5.5), error));
    MESSAGE("build con R 5,5: " << error);
    const GeometryReport r = validate_text(corner(5.5));
    print_failures(r);
    REQUIRE(r.failures.size() == 1);
    CHECK(r.failures[0].kind == GeometryFailureKind::Fold);
    CHECK(r.failures[0].s_begin == doctest::Approx(50.0));
    CHECK(r.failures[0].s_end == doctest::Approx(50.0 + 0.5 * kPi * 5.5).epsilon(0.01));
    CHECK(r.failures[0].value == doctest::Approx(1.5));
    CHECK(r.failures[0].limit == doctest::Approx(1.55));
    // build() da la primera sección de la banda que falla: 2 m antes del arco, en la recta que
    // llega a él (medido: s = 48,00). La capa 1 lo da desde el inicio del arco.
    CHECK(build_error_inside(error, r.failures[0], 2.5));
}

TEST_CASE("geometry_validator: the fold wall grows with the grade (review change 4)") {
    // R 5,6 (r = 0,1 m de la cabeza al centro): al 6 % la cara del abanico queda en 76,8° y carga;
    // al 12 %, pasa de 80° y no cargan ninguno.
    std::string error;
    CHECK(track_loads(corner(5.6, 0.06), error));
    const GeometryReport low = validate_text(corner(5.6, 0.06));
    print_failures(low);
    CHECK(low.ok());
    CHECK_FALSE(track_loads(corner(5.6, 0.12), error));
    MESSAGE("build con R 5,6 al 12 %: " << error);
    const GeometryReport high = validate_text(corner(5.6, 0.12));
    print_failures(high);
    REQUIRE(high.failures.size() == 1);
    CHECK(high.failures[0].kind == GeometryFailureKind::Fold);
    CHECK(high.failures[0].value == doctest::Approx(1.6));
    CHECK(high.failures[0].limit > 1.6);
    CHECK(build_error_inside(error, high.failures[0]));
}

TEST_CASE("geometry_validator: the fold with spirals loads like the plain arc (premise 5)") {
    // Clotoides de 10 y 20 m a un arco de R 5,6 con núcleo 4, en llano: si build() las rechazara,
    // fold_margin no bastaría (revisión del plan, cambio 5).
    std::string error;
    // Con 10 m de clotoide no caben 90° en R 5,6 (la clotoide ya gira 51°): horquilla de 180°.
    for (const double spiral : {10.0}) {
        const bool loads = track_loads(corner(5.6, 0.0, spiral, kPi), error);
        MESSAGE("clotoides de " << spiral << " m: " << (loads ? "carga" : error));
        CHECK(loads);
        CHECK(validate_text(corner(5.6, 0.0, spiral, kPi)).ok());
    }
}

TEST_CASE("geometry_validator: a loop of more than one turn in less than 50 m") {
    // Clotoide de 10 m a R 6, arco de 28,75 m y clotoide de vuelta: (28,75 + 10)/6 rad = 370°.
    const GeometryReport r = validate_text(stage_text(
        "straight 100\nspiral 10 inf 6\narc 28.75 6\nspiral 10 6 inf\nstraight 100\n", 248.75));
    print_failures(r);
    // Solo el lazo: la recta de salida sigue hacia el norte, lejos de la de entrada, y el lazo se
    // pisa a sí mismo con |Δs| < 50 (R 6 − núcleo 4 = 2 m: tampoco hay pliegue).
    REQUIRE(r.failures.size() == 1);
    const GeometryFailure& f = r.failures[0];
    CHECK(f.kind == GeometryFailureKind::Loop);
    CHECK(f.s_begin == doctest::Approx(100.0));
    CHECK(f.s_end == doctest::Approx(148.75));
    CHECK(f.value == doctest::Approx(38.75 / 6.0));
}

TEST_CASE("geometry_validator: a 20 percent ramp fails the grade") {
    // Del 0 al 20 % con curvas verticales de 40 m (R 200) en 100 y 200: |g| > 16 % en 112–188.
    const GeometryReport r = validate_text(stage_text(
        "straight 300\n", 300.0, "pvi 0 0 0\npvi 100 0 40\npvi 200 20 40\npvi 300 20 0\n"));
    print_failures(r);
    REQUIRE(r.failures.size() == 1);
    const GeometryFailure& f = r.failures[0];
    CHECK(f.kind == GeometryFailureKind::Grade);
    CHECK(f.s_begin == doctest::Approx(112.0));
    CHECK(f.s_end == doctest::Approx(188.0));
    CHECK(f.value == doctest::Approx(0.20));
    CHECK(f.limit == 0.16);
}

TEST_CASE("geometry_validator: a crest of R 60, a sag of R 80 and a PVI without curve") {
    {
        const GeometryReport r = validate_text(
            stage_text("straight 300\n", 300.0, "pvi 0 0 0\npvi 150 15 12\npvi 300 0 0\n"));
        REQUIRE(r.failures.size() == 1);
        CHECK(r.failures[0].kind == GeometryFailureKind::CrestRadius);
        CHECK(r.failures[0].s_begin == doctest::Approx(144.0));
        CHECK(r.failures[0].s_end == doctest::Approx(156.0));
        CHECK(r.failures[0].value == doctest::Approx(60.0));
    }
    {
        const GeometryReport r = validate_text(
            stage_text("straight 300\n", 300.0, "pvi 0 0 0\npvi 150 -15 16\npvi 300 0 0\n"));
        REQUIRE(r.failures.size() == 1);
        CHECK(r.failures[0].kind == GeometryFailureKind::SagRadius);
        CHECK(r.failures[0].s_begin == doctest::Approx(142.0));
        CHECK(r.failures[0].s_end == doctest::Approx(158.0));
        CHECK(r.failures[0].value == doctest::Approx(80.0));
    }
    {
        const GeometryReport r = validate_text(
            stage_text("straight 300\n", 300.0, "pvi 0 0 0\npvi 150 7.5 0\npvi 300 0 0\n"));
        REQUIRE(r.failures.size() == 1);
        CHECK(r.failures[0].kind == GeometryFailureKind::CrestRadius);
        CHECK(r.failures[0].s_begin == doctest::Approx(150.0));
        CHECK(r.failures[0].s_end == doctest::Approx(150.0));
        CHECK(r.failures[0].value == 0.0);
    }
}

TEST_CASE("geometry_validator: a sudden bank ramp fails the bank rate change at both joints") {
    // Del 0 al 6 % en 2 m: 3 %/m, frente a 13,2/9 = 1,47 %/m.
    const GeometryReport r = validate_text(
        stage_text("straight 300\n", 300.0, {}, "bank 0 0\nbank 100 0\nbank 102 6\nbank 300 6\n"));
    print_failures(r);
    REQUIRE(r.failures.size() == 2);
    CHECK(r.failures[0].kind == GeometryFailureKind::BankRateChange);
    CHECK(r.failures[0].s == 100.0);
    CHECK(r.failures[0].value == doctest::Approx(0.03));
    CHECK(r.failures[1].kind == GeometryFailureKind::BankRateChange);
    CHECK(r.failures[1].s == 102.0);
    CHECK(r.failures[1].value == doctest::Approx(0.03));
}

TEST_CASE("geometry_validator: a stage shorter than the pass gap gives an empty report") {
    const GeometryReport r = validate_text(stage_text("straight 30\n", 30.0));
    CHECK(r.ok());
    CHECK(r.stats.samples > 0);
}

TEST_CASE("geometry_validator: the same stage gives the same report twice") {
    const std::string text = closing_hairpin(3.0).text;
    const std::vector<std::string> texts = {rally::tests::lazadas_stage_text(),
                                            rally::tests::sierra_stage_text(), text};
    for (const std::string& t : texts) {
        const GeometryReport a = validate_text(t);
        const GeometryReport b = validate_text(std::string(t));
        REQUIRE(a.failures.size() == b.failures.size());
        for (std::size_t k = 0; k < a.failures.size(); ++k) {
            const GeometryFailure& x = a.failures[k];
            const GeometryFailure& y = b.failures[k];
            CHECK(x.kind == y.kind);
            CHECK(x.s_begin == y.s_begin);
            CHECK(x.s_end == y.s_end);
            CHECK(x.paired == y.paired);
            CHECK(x.other_begin == y.other_begin);
            CHECK(x.other_end == y.other_end);
            CHECK(x.s == y.s);
            CHECK(x.other_s == y.other_s);
            CHECK(x.value == y.value);
            CHECK(x.limit == y.limit);
        }
        CHECK(a.stats.min_gap == b.stats.min_gap);
        CHECK(a.stats.min_axis_distance == b.stats.min_axis_distance);
        CHECK(a.stats.samples == b.stats.samples);
    }
}

TEST_CASE("geometry_validator: the 30 km synthetic stage only fails the bank rate change") {
    // Carga en StageTrack::build (stage_measure): la planta y el alzado tienen que pasar. Sus
    // clotoides cortas cambian el ritmo del peralte de golpe (hallazgo del lote 6).
    const GeometryReport r = validate_text(rally::tests::synthetic_stage_30km());
    CHECK(count_kind(r, GeometryFailureKind::BankRateChange) == r.failures.size());
    CHECK(r.failures.size() > 0);
    MESSAGE("30 km: " << r.failures.size() << " juntas de peralte, la peor "
                      << r.stats.max_bank_rate_change * 100.0 << " %/m");
}
