#include "band_report.h"
#include "sim/stage_ground.h"
#include "sim/stage_track.h"
#include "stage_driver.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstdint>
#include <string>

// La banda de entorno del formato 2 (tarea formato-2, lote 6; mensajes/formato-2-plan.md): las
// premisas P1, P2 y P3 y los criterios 3, 4, 5, 6 y 9 sobre la geometría del suelo del juego, sin
// Jolt.

using rally::sim::StageGround;
using rally::sim::StageTrack;

namespace {

#ifdef NDEBUG
constexpr bool kFull = true;
#else
constexpr bool kFull = false;
#endif

StageTrack load(const std::string& text) {
    StageTrack track;
    const rally::sim::StageParseResult r = StageTrack::build(text, track);
    INFO(r.error);
    REQUIRE(r.ok);
    return track;
}

StageGround band(const StageTrack& track) { return StageGround::build(track); }

void check_faces(const char* name, const std::string& text) {
    const StageTrack track = load(text);
    const StageGround g = band(track);
    const rally::tests::BandGeometry b = rally::tests::band_geometry(g);
    MESSAGE(std::string(name), ": ", g.sections().size(), " secciones, ", b.triangles,
            " triángulos; ", b.inverted, " invertidos, ", b.zero_area, " sin área (la menor ",
            b.min_area, " m²), la más empinada ", b.steepest, "°; abanicos ", b.fan_sides,
            ", enfrentados ", b.meet_sides, ", en rampa ", b.ramp_sides, ", recortados ",
            b.clamped_sides, "; pies de más ", g.band_feet_overflows(), "; cuerda pendiente ",
            g.band_refine_pending());
    CHECK(g.band_error().empty());
    CHECK(g.band_bad_triangles() == 0);
    CHECK(b.inverted == 0);
    CHECK(b.zero_area == 0);
    CHECK(b.over_80 == 0);
    CHECK(b.slope_over_material == 0); // las más empinadas que la tierra son muro
    CHECK(b.clamped_sides == 0);
    CHECK(g.band_feet_overflows() == 0);
    CHECK(g.band_refine_pending() == 0);
}

} // namespace

TEST_CASE("stage_band: no band face is inverted, flat or steeper than 80 degrees") {
    check_faces("lazadas", rally::tests::lazadas_stage_text());
    // Irregularidad (premortem del §4 de la respuesta del consultor a la parte A): la banda con el
    // borde real y la cuerda de 5 cm del borde exterior del arcén.
    check_faces("lazadas_irregular", rally::tests::lazadas_irregular_stage_text());
    check_faces("hairpin_flat", rally::tests::stage_file("hairpin_flat.stage"));
    check_faces("curva de R 6", rally::tests::tight_corner_stage());
    check_faces("peralte 10 %", rally::tests::max_bank_stage());
    check_faces("horquilla apilada al 3 %", rally::tests::stacked_stage(0.03));
    if constexpr (kFull) {
        check_faces("sintético 30 km", rally::tests::synthetic_stage_30km());
    }
}

TEST_CASE("stage_band: the ditch starts at the shoulder edge vertex of the core") {
    // Criterio 4 (sin escalón arcén–cuneta): el primer tramo de la cuneta usa el mismo índice de
    // vértice que el borde del arcén del núcleo, a los dos lados de cada sección.
    const StageTrack track = load(rally::tests::lazadas_stage_text());
    const StageGround g = band(track);
    const std::size_t per = g.vertices_per_section();
    const std::size_t n = (per - 7) / 2;
    int shared = 0;
    for (const rally::sim::StageTriangle& t : g.triangles()) {
        if (t.look != rally::sim::StageLook::Ditch && t.look != rally::sim::StageLook::Wall) {
            continue;
        }
        for (const std::uint32_t v : {t.a, t.b, t.c}) {
            const std::size_t column = v % per;
            if (column == n + 1 || column == n + 5) {
                ++shared; // E del núcleo
            }
        }
    }
    MESSAGE(shared, " esquinas de la cuneta en el vértice del borde del arcén");
    // Cada tramo entre secciones tiene, a cada lado, dos triángulos de cuneta con E.
    CHECK(shared >= static_cast<int>(3 * 2 * (g.sections().size() - 1)));
}

TEST_CASE("stage_band: no band face is above the road or the shoulder") {
    // Criterio 3 (P3): 10 000 rayos verticales en los núcleos, ninguna cara de la banda encima. Y
    // en lazadas_irregular, con los núcleos reales (irregularidad).
    for (const int which : {0, 1, 2}) {
        const char* name = which == 0   ? "lazadas"
                           : which == 1 ? "hairpin_flat"
                                        : "lazadas_irregular";
        const StageTrack track = load(which == 0   ? rally::tests::lazadas_stage_text()
                                      : which == 1 ? rally::tests::stage_file("hairpin_flat.stage")
                                                   : rally::tests::lazadas_irregular_stage_text());
        const StageGround g = band(track);
        double above = 0.0;
        const int wrong = rally::tests::core_rays_wrong(g, track, kFull ? 10000 : 1000, above);
        MESSAGE(std::string(name), ": ", wrong,
                " rayos con la banda encima del núcleo; lo más alto, ",
                1000.0 * std::max(above, -1.0),
                " mm (−1000 si ninguna cara de la banda cubre los puntos)");
        CHECK(wrong == 0);
    }
}

TEST_CASE("stage_band: the wall between the arms of lazadas stays under 80 degrees") {
    // P1: la pendiente de la tira de la cabeza al eje medio, sección a sección; la mayor, con su
    // s (la medida de la parte A: 77,92° en s ≈ 657,75 y 830,71, entre el brazo de entrada y el
    // central).
    const StageTrack track = load(rally::tests::lazadas_stage_text());
    const StageGround g = band(track);
    const rally::tests::BandGeometry b = rally::tests::band_geometry(g);
    const double degrees = std::atan(b.worst.slope) * 180.0 / 3.14159265358979323846;
    MESSAGE("muro más empinado: ", degrees, "° en s = ", b.worst.s, " (lado ", b.worst.side,
            "), frente a s = ", b.worst.other_s);
    CHECK(b.worst.slope <= rally::sim::kStageWallMaxSlope);
    CHECK(b.walls > 0);
}

TEST_CASE("stage_band: two passes that need a wall over 80 degrees do not load and the error has "
          "its s") {
    // Criterio 9: al 10 % entre brazos de una horquilla de R 6 con 2 m entre cabezas de cuneta, el
    // muro pasa de 80° y StageTrack::build no carga, con la s; al 3 %, carga. Y dos núcleos a 2,9 m
    // (la validación de 1,5 m los deja; respuesta del consultor a la parte A, §2.2): la cuneta no
    // cabe. Con error, el StageTrack de salida queda como estaba.
    const auto fails = [](const std::string& text, const char* name) {
        StageTrack track;
        const rally::sim::StageParseResult r = StageTrack::build(text, track);
        MESSAGE(std::string(name), ": ", r.error);
        CHECK_FALSE(r.ok);
        CHECK(r.error.rfind("s = ", 0) == 0);
        CHECK(r.error.find("no cabe el talud entre pasadas") != std::string::npos);
        CHECK(track.band_cache() == nullptr);
    };
    fails(rally::tests::stacked_stage(0.10), "horquilla apilada al 10 %");
    const StageTrack gentle = load(rally::tests::stacked_stage(0.03));
    CHECK(rally::sim::stage_band_error(gentle).empty());
    const std::string plan = "straight 100\narc " +
                             rally::tests::stage_number(10.0 * 3.14159265358979323846) +
                             " 10\narc 30 100\narc 30 -100\nstraight 20\narc " +
                             rally::tests::stage_number(15.0 * 3.14159265358979323846) + " -30\n";
    const double length =
        100.0 + 10.0 * 3.14159265358979323846 + 60.0 + 20.0 + 15.0 * 3.14159265358979323846;
    fails(rally::tests::simple_stage(plan, length), "núcleos a 2,9 m");
}

namespace {

// Los casos de la revisión R2 de Codex (mensajes/lote-12/soldadura-casos/): horquillas de un tramo
// recto, uno o dos arcos y otro recto, con la sección [plan], el PIV final y la sección [width].
std::string weld_case(const char* plan, const char* last_pvi, const char* width) {
    return std::string("format = 2\nname = soldadura\nstart_x = 0\nstart_z = 0\n"
                       "start_heading_deg = 0\nstart_height = 0\n\n[plan]\n") +
           plan + "\n[profile]\npvi 0 0 0\n" + last_pvi + "\n\n[bank]\nbank 0 0\n\n[width]\n" +
           width + "\n[surface]\nsurface 0 gravel\n";
}

constexpr const char* kWidthB = "width 0 5.032 3\nwidth 19.96 5.032 3\nwidth 20 5 3\n"
                                "width 24 2.86 3\nwidth 66.3 2.86 3\nwidth 70.3 4.98 3\n"
                                "width 70.34 4.98 3\n";
constexpr const char* kWidthB250 = "width 0 5.032 3\nwidth 19.96 5.032 3\nwidth 20 5 3\n"
                                   "width 24 2.50 3\nwidth 66.3 2.50 3\nwidth 70.3 4.98 3\n"
                                   "width 70.34 4.98 3\n";

// Una horquilla del barrido de la respuesta 3 (§2: arco partido en dos, ancho variable) que no cabe
// en ninguno de los dos intentos: el primero falla en s = 17,25 y el segundo, en s = 61,16.
constexpr const char* kBothFail = "format = 1\nname = b\nstart_x = 0\nstart_z = 0\n"
                                  "start_heading_deg = 0\nstart_height = 0\n[plan]\n"
                                  "straight 10.621997997630388\n"
                                  "arc 25.68588359377188 14.374530752934515\n"
                                  "arc 25.68588359377188 14.374530752934515\n"
                                  "straight 22.190268898382783\n"
                                  "[profile]\npvi 0 0 0\npvi 84.18403408355692 0 0\n"
                                  "[bank]\nbank 0 0\n[width]\n"
                                  "width 0 2.762166359089315 2.762166359089315\n"
                                  "width 42.09201704177846 2.892731518205255 2.9691118304617703\n"
                                  "[surface]\nsurface 0 gravel\n";

// Otra del mismo barrido, que carga al primer intento y cuyo suelo cambiaría si se soldara siempre
// (125 de las 1425 de 2000 que cargan al primero): protege la regla del §2.2.
constexpr const char* kLoadsFirst =
    "format = 1\nname = b\nstart_x = 0\nstart_z = 0\n"
    "start_heading_deg = 0\nstart_height = 0\n[plan]\n"
    "straight 32.48645211290568\n"
    "arc 44.1822226315413 13.091596197872422\n"
    "straight 20.858128214720637\n"
    "[profile]\npvi 0 0 0\npvi 97.52680295916761 6.003484017182228 0\n"
    "[bank]\nbank 0 4.607703976798803\n[width]\n"
    "width 0 2.4668041225522757 2.4668041225522757\n"
    "[surface]\nsurface 0 gravel\n";

struct WeldBuilt {
    StageTrack track;
    std::string error;
    std::uint64_t hash = 0; // 0 si no carga
};

// El tramo, su error y el hash del suelo (con el mensaje).
WeldBuilt weld_build(const char* name, const std::string& text) {
    WeldBuilt out;
    const rally::sim::StageParseResult r = StageTrack::build(text, out.track);
    out.error = r.error;
    out.hash = r.ok ? StageGround::build(out.track).hash() : 0;
    char hex[17] = {};
    std::to_chars(hex, hex + 16, out.hash, 16);
    MESSAGE(std::string(name), ": ", r.ok ? "carga" : r.error, ", suelo 0x", std::string(hex));
    return out;
}

// Los finales de abanico de un tramo llano y sin peralte, coherentes (lo que pide la revisión R2,
// «Qué conservar»): end_u es la distancia en planta del borde del arcén al final y plane_gap, la
// altura del final sobre el plano del arcén (0 m). Cuenta los que no.
int incoherent_fans(const StageTrack& track) {
    const rally::sim::StageBandCache* cache = track.band_cache();
    REQUIRE(cache != nullptr);
    int fans = 0;
    int wrong = 0;
    for (std::size_t i = 0; i < cache->sides.size(); ++i) {
        const rally::sim::StageBandSide& side = cache->sides[i];
        if (side.kind != rally::sim::StageBandKind::Fan) {
            continue;
        }
        ++fans;
        const rally::sim::StageRoadPose road = track.road(side.s);
        const double t = road.edges.outer(side.side) * static_cast<double>(side.side);
        const double ex = road.pose.x + t * std::cos(road.pose.heading);
        const double ez = road.pose.z + t * std::sin(road.pose.heading);
        const rally::sim::StageBandEnd& end = cache->ends[i];
        const double u = std::hypot(end.x - ex, end.z - ez);
        if (std::abs(u - side.end_u) > 1.0e-4 || std::abs(side.plane_gap - side.end_y) > 1.0e-9) {
            ++wrong;
        }
    }
    MESSAGE(fans, " lados de abanico, ", wrong, " incoherentes");
    CHECK(fans > 0);
    return wrong;
}

} // namespace

TEST_CASE("stage_band: the weld retry keeps the floor of A, B and B250 and loads a split arc") {
    // Respuesta 3 del consultor a validador-geometria (lote 12), §2 y §3. La banda se resuelve
    // como siempre y, solo si no cabe, otra vez soldando los finales seguidos que caen en el mismo
    // punto. A (dos radios casi iguales), B (rampa parcial) y B250 (B con semiancho 2,50 m) cargan
    // al primer intento: su suelo es el de da12781, bit a bit (los hashes, medidos también con el
    // segundo intento quitado). Soldar siempre no les cambia el suelo; a D (del barrido, carga al
    // primero), sí: su hash protege la regla. C1 (un arco de 46 m, R − núcleo 10,2 m) y C2 (el
    // mismo partido en dos) solo cargan al segundo y dan el mismo suelo, con los abanicos
    // coherentes. C3 (R − núcleo 9,5 m: abanico ya en el primer intento): el arco entero carga al
    // primero con el suelo de da12781; partido en dos, da12781 lo rechaza (dos centros en el mismo
    // punto) y el segundo intento le da el mismo suelo que al entero.
    const std::string a = weld_case("straight 20\narc 22 13.996\narc 22 14.002\nstraight 20\n",
                                    "pvi 84 0 0", "width 0 3 3\n");
    const std::string b =
        weld_case("straight 20\narc 50.3 -16.005\nstraight 20\n", "pvi 90.3 0.0903 0", kWidthB);
    const std::string b250 =
        weld_case("straight 20\narc 50.3 -16.005\nstraight 20\n", "pvi 90.3 0.0903 0", kWidthB250);
    CHECK(weld_build("A", a).hash == 0xdbd66ce43f4d713bull);
    CHECK(weld_build("B", b).hash == 0x0d8e2df491a0099bull);
    CHECK(weld_build("B250", b250).hash == 0xfa20d1633cb7dc18ull);
    CHECK(weld_build("D", kLoadsFirst).hash == 0x61bd686c673859c7ull);

    const WeldBuilt c1 = weld_build(
        "C1", weld_case("straight 20\narc 46 14.2\nstraight 20\n", "pvi 86 0 0", "width 0 3 3\n"));
    const WeldBuilt c2 =
        weld_build("C2", weld_case("straight 20\narc 23 14.2\narc 23 14.2\nstraight 20\n",
                                   "pvi 86 0 0", "width 0 3 3\n"));
    REQUIRE(c1.hash != 0);
    REQUIRE(c2.hash != 0);
    CHECK(c1.hash == c2.hash);
    CHECK(c1.hash == 0x13ea8ff7157c5ee4ull);
    CHECK(incoherent_fans(c1.track) == 0);
    CHECK(incoherent_fans(c2.track) == 0);

    const WeldBuilt whole =
        weld_build("C3 entero", weld_case("straight 20\narc 46 13.5\nstraight 20\n", "pvi 86 0 0",
                                          "width 0 3 3\n"));
    const WeldBuilt split =
        weld_build("C3 partido", weld_case("straight 20\narc 23 13.5\narc 23 13.5\nstraight 20\n",
                                           "pvi 86 0 0", "width 0 3 3\n"));
    CHECK(whole.hash == 0x80b14fdf057be7dbull);
    CHECK(split.hash == whole.hash);
}

TEST_CASE("stage_band: when the weld retry does not fit either the error is the first one") {
    // Respuesta 3, §2.3: si el segundo intento tampoco cabe, el error es el del primero (el
    // soldado fallaría en s = 61,16).
    const WeldBuilt both = weld_build("los dos fallan", kBothFail);
    CHECK(both.hash == 0);
    CHECK(both.error == "s = 17.25: no cabe el talud entre pasadas");
}

TEST_CASE("stage_band: other_feet sees the other arm and counts what does not fit") {
    // Entre el brazo de entrada y el central de lazadas (s 700 y su enfrente): un pie de otra
    // parte; con capacidad 0, se cuenta sin escribir.
    const StageTrack track = load(rally::tests::lazadas_stage_text());
    const rally::sim::StagePose p = track.pose(700.0);
    const double t = p.half_width_right + rally::sim::kStageShoulderWidth + 3.0;
    const double x = p.x + t * std::cos(p.heading);
    const double z = p.z + t * std::sin(p.heading);
    rally::sim::StageProjection feet[4];
    const int count = track.other_feet(x, z, 700.0, 1.0, feet, 4);
    REQUIRE(count >= 1);
    bool central = false;
    for (int k = 0; k < count && k < 4; ++k) {
        central = central || (feet[k].s > 760.0 && feet[k].s < 830.0);
        CHECK(std::abs(feet[k].s - 700.0) > 1.0);
    }
    CHECK(central);
    CHECK(track.other_feet(x, z, 700.0, 1.0, feet, 0) == count);
}
