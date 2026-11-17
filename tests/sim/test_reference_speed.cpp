// Velocidad de referencia del tramo (tarea velocidad-referencia, lote 8): sim/reference_speed.h.

#include "new_counter.h"
#include "sim/reference_speed.h"
#include "sim/stage_axis.h"
#include "sim/stage_track.h"
#include "stage_driver.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <bit>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <string>

using rally::sim::ReferenceCar;
using rally::sim::ReferenceCornerSpeed;
using rally::sim::ReferenceGrade;
using rally::sim::ReferenceLimit;
using rally::sim::ReferenceSpeedProfile;
using rally::sim::StageAxis;

namespace {

constexpr double kPi = 3.14159265358979323846;
constexpr double kDeg = kPi / 180.0;
constexpr double kG = 9.81;

// Perfil de lazadas.stage (criterio 6: fijo, el mismo en Debug y en Release). Cambia a propósito
// solo si cambia el mecanismo o el coche de referencia.
constexpr std::uint64_t kExpectedLazadasReferenceHash = 0xcdca'c1a5'd50a'96dcull;

StageAxis load(const std::string& text) {
    StageAxis axis;
    const rally::sim::StageParseResult r = StageAxis::parse(text, axis);
    INFO(r.error);
    REQUIRE(r.ok);
    return axis;
}

// Tramo de grava de semiancho 3 con la planta, el alzado y el peralte dados (en el texto, el
// peralte va en tanto por ciento). Buscado en tests/sim/common/ y test_stage_axis.cpp:
// simple_stage() no tiene peralte ni curva vertical y la de test_stage_axis no se puede incluir.
std::string stage_text(const std::string& plan, const std::string& profile,
                       const std::string& bank) {
    return "format = 1\nname = referencia\nstart_x = 0\nstart_z = 0\nstart_heading_deg = 0\n"
           "start_height = 0\n[plan]\n" +
           plan + "[profile]\n" + profile + "[bank]\n" + bank +
           "[width]\nwidth 0 3 3\n[surface]\nsurface 0 gravel\n";
}

std::string flat_profile(double length) {
    return "pvi 0 0 0\npvi " + rally::tests::stage_number(length) + " 0 0\n";
}

// Peralte constante en todo el tramo, en tanto por uno.
std::string constant_bank(double bank) {
    return "bank 0 " + rally::tests::stage_number(bank * 100.0) + "\n";
}

// (μ + tan θ)/(1 − μ·tan θ) con tan θ a favor de la curva.
double grip_factor(double mu, double tan_theta) {
    return (mu + tan_theta) / (1.0 - mu * tan_theta);
}

// La ley de aceleración integrada: la distancia para ir de 0 a v con a(v) = a0·(1 − v/vt) es
// (vt/a0)·vt·(−x − ln(1 − x)), x = v/vt. Se invierte por bisección.
double exact_speed_after(const ReferenceCar& car, double distance) {
    double lo = 0.0;
    double hi = car.top_speed * (1.0 - 1e-12);
    for (int k = 0; k < 200; ++k) {
        const double v = 0.5 * (lo + hi);
        const double x = v / car.top_speed;
        const double d = car.top_speed * car.top_speed / car.accel * (-x - std::log(1.0 - x));
        (d < distance ? lo : hi) = v;
    }
    return lo;
}

std::size_t sample_at(const ReferenceSpeedProfile& p, double s) {
    return static_cast<std::size_t>(std::llround((s - p.s_begin()) / p.step()));
}

std::string grade_name(ReferenceGrade g) {
    switch (g) {
    case ReferenceGrade::G1:
        return "1";
    case ReferenceGrade::G2:
        return "2";
    case ReferenceGrade::G3:
        return "3";
    case ReferenceGrade::G4:
        return "4";
    case ReferenceGrade::G5:
        return "5";
    case ReferenceGrade::G6:
        return "6";
    case ReferenceGrade::Hairpin:
        return "H";
    }
    return "?";
}

bool same_bits(double a, double b) {
    return std::bit_cast<std::uint64_t>(a) == std::bit_cast<std::uint64_t>(b);
}

} // namespace

TEST_CASE("reference speed: a long circular curve runs at the lateral limit with its bank") {
    const ReferenceCar car;
    // Recta de 300 m, arco de 400 m de R 100 (de 300 a 700) y recta de 300 m.
    struct Case {
        std::string name;
        double radius;    // con signo: + derecha
        double bank;      // del .stage, en tanto por uno: + sube a la derecha
        double tan_theta; // a favor de la curva
        double expected;  // m/s, a mano (revisión del plan, cambio 2)
    };
    const Case cases[] = {
        {"llana a derechas", 100.0, 0.0, 0.0, 26.58},
        {"llana a izquierdas", -100.0, 0.0, 0.0, 26.58},
        {"a derechas con peralte a favor del 6 %", 100.0, -0.06, 0.06, 28.28},
        {"a izquierdas con peralte a favor del 6 %", -100.0, 0.06, 0.06, 28.28},
        {"a derechas con contraperalte del 6 %", 100.0, 0.06, -0.06, 24.91},
    };
    for (const Case& c : cases) {
        const std::string plan =
            "straight 300\narc 400 " + rally::tests::stage_number(c.radius) + "\nstraight 300\n";
        const StageAxis axis = load(stage_text(plan, flat_profile(1000.0), constant_bank(c.bank)));
        const ReferenceSpeedProfile p = ReferenceSpeedProfile::build(axis);
        const double formula =
            std::sqrt(kG * std::abs(c.radius) * grip_factor(car.mu, c.tan_theta));
        const double mid = p.speed(500.0);
        INFO(c.name, ": v ", mid, " m/s, fórmula ", formula, " m/s");
        CHECK(std::abs(formula / c.expected - 1.0) <= 0.001);
        CHECK(std::abs(mid / formula - 1.0) <= 0.01);
        // Arco a tope: las 200 muestras de [400, 600], Lateral y constantes a ±0,1 %.
        double lo = 1e9;
        double hi = 0.0;
        int lateral = 0;
        for (std::size_t i = sample_at(p, 400.0); i < sample_at(p, 600.0); ++i) {
            lo = std::min(lo, p.sample_speed(i));
            hi = std::max(hi, p.sample_speed(i));
            lateral += p.sample_active_limit(i) == ReferenceLimit::Lateral ? 1 : 0;
        }
        CHECK(lateral == 200);
        CHECK(hi / lo - 1.0 <= 0.001);
        MESSAGE(c.name, ": ", mid * 3.6, " km/h (fórmula ", formula * 3.6, ")");
    }
}

TEST_CASE("reference speed: braking before a curve and accelerating after it follow the limits") {
    const ReferenceCar car;
    // Recta de 600 m, arco de R 60 (100 m, de 600 a 700) y recta de 600 m.
    const StageAxis axis = load(
        stage_text("straight 600\narc 100 60\nstraight 600\n", flat_profile(1300.0), "bank 0 0\n"));
    const ReferenceSpeedProfile p = ReferenceSpeedProfile::build(axis);
    const double ds = p.step();
    int braking = 0;
    int accelerating = 0;
    double worst_brake = 0.0;
    double worst_accel = 0.0;
    for (std::size_t i = 0; i + 1 < p.sample_count(); ++i) {
        const double v0 = p.sample_speed(i);
        const double v1 = p.sample_speed(i + 1);
        const double dv2 = (v1 * v1 - v0 * v0) / ds;
        // Cotas en todas partes: no frena más que la referencia ni acelera más que a(v).
        CHECK(-dv2 <= 2.0 * car.brake * (1.0 + 1e-9));
        CHECK(dv2 <= 2.0 * car.accel_at(v0) * (1.0 + 1e-9) + 1e-12);
        const double s0 = p.sample_s(i);
        const double s1 = p.sample_s(i + 1);
        // En recta, κ = 0 en las dos muestras (factor de la elipse 1): las pendientes exactas. La
        // última muestra de la recta antes del arco no entra: su paso hacia atrás parte del arco.
        const bool approach = s0 >= 0.0 && s1 < 600.0;
        const bool exit = s0 > 700.0 && s1 <= 1300.0;
        if (approach && p.sample_active_limit(i) == ReferenceLimit::Braking &&
            p.sample_active_limit(i + 1) == ReferenceLimit::Braking) {
            ++braking;
            worst_brake = std::max(worst_brake, std::abs(-dv2 / (2.0 * car.brake) - 1.0));
        }
        if (exit && p.sample_active_limit(i) == ReferenceLimit::Accelerating &&
            p.sample_active_limit(i + 1) == ReferenceLimit::Accelerating) {
            ++accelerating;
            worst_accel = std::max(worst_accel, std::abs(dv2 / (2.0 * car.accel_at(v0)) - 1.0));
        }
    }
    MESSAGE("frenada: ", braking, " intervalos, peor desvío ", worst_brake * 100.0,
            " %; aceleración: ", accelerating, " intervalos, peor desvío ", worst_accel * 100.0,
            " %; v en el arco ", p.speed(650.0) * 3.6, " km/h");
    // La frenada empieza donde se cruzan las dos pasadas (≈ 100 m antes del arco: de 42,9 a
    // 20,6 m/s a 7 m/s²); la salida, ≈ 599 m acelerando.
    CHECK(braking >= 90);
    CHECK(accelerating >= 550);
    CHECK(worst_brake <= 0.01);
    CHECK(worst_accel <= 0.01);
    CHECK(std::abs(p.speed(650.0) / std::sqrt(kG * 60.0 * car.mu) - 1.0) <= 0.01);
}

TEST_CASE("reference speed: from a standing start the profile follows the integrated law") {
    const ReferenceCar car;
    const StageAxis axis = load(stage_text("straight 2000\n", flat_profile(2000.0), "bank 0 0\n"));
    const ReferenceSpeedProfile p = ReferenceSpeedProfile::build(axis);
    CHECK(p.s_begin() == -rally::sim::kStageEntryLength);
    CHECK(p.sample_s(p.sample_count() - 1) >= axis.length() + rally::sim::kStageRunoffLength);
    CHECK(p.speed(-10.0) == 0.0);
    CHECK(p.speed(car.start_s) == 0.0);
    CHECK(p.active_limit(car.start_s) == ReferenceLimit::Start);
    // Parado en −5: v(0) tras 5 m y el crucero en s = 1000 (1005 m), frente a la ley integrada.
    const double v0 = exact_speed_after(car, 0.0 - car.start_s);
    const double v1000 = exact_speed_after(car, 1000.0 - car.start_s);
    MESSAGE("v(0) ", p.speed(0.0), " m/s (exacta ", v0, "); v(1000) ", p.speed(1000.0),
            " m/s (exacta ", v1000, ")");
    CHECK(std::abs(p.speed(0.0) / v0 - 1.0) <= 0.01);
    CHECK(std::abs(p.speed(1000.0) / v1000 - 1.0) <= 0.01);
    CHECK(p.active_limit(1000.0) == ReferenceLimit::Accelerating);
    for (std::size_t i = 0; i < p.sample_count(); ++i) {
        CHECK(p.sample_speed(i) <= car.top_speed);
    }
    CHECK(p.speed(axis.length() + rally::sim::kStageRunoffLength) == 0.0);
}

TEST_CASE("reference speed: a crest caps the speed so the car does not take off") {
    // Recta de 2200 m con una cresta de 40 m de +10 % a −10 % en 1100: κ_v = 0,2/40 = 0,005.
    const StageAxis axis = load(
        stage_text("straight 2200\n", "pvi 0 0 0\npvi 1100 110 40\npvi 2200 0 0\n", "bank 0 0\n"));
    const ReferenceSpeedProfile p = ReferenceSpeedProfile::build(axis);
    const double kv = 0.2 / 40.0;
    const double takeoff = std::sqrt(kG / kv); // 44,29 m/s
    for (std::size_t i = sample_at(p, 1080.0); i < sample_at(p, 1120.0); ++i) {
        INFO("s ", p.sample_s(i), ": v ", p.sample_speed(i), " m/s");
        CHECK(p.sample_speed(i) <= takeoff * (1.0 + 1e-12));
    }
    CHECK(std::abs(p.speed(1100.0) / takeoff - 1.0) <= 0.01);
    CHECK(p.active_limit(1100.0) == ReferenceLimit::Crest);
    // Sin el tope llegaría más rápido: la cresta es un salto, con su s.
    REQUIRE(p.jumps().size() == 1);
    const rally::sim::ReferenceJump& j = p.jumps().front();
    MESSAGE("salto: s ", j.s_start, "–", j.s_end, ", κ_v ", j.vertical_curvature, ", v ",
            j.speed * 3.6, " km/h, sin el tope ", j.speed_free * 3.6, " km/h (despega a ",
            takeoff * 3.6, ")");
    CHECK(j.s_start >= 1080.0);
    CHECK(j.s_end < 1120.0);
    CHECK(j.speed_free > takeoff);
    CHECK(std::abs(j.vertical_curvature - kv) <= 1e-12);
}

TEST_CASE("reference speed: a curve over a crest combines both limits") {
    const ReferenceCar car;
    // Arco de R 150 a derechas de 300 a 700, con peralte a favor del 2 %, y una cresta de 60 m de
    // +8 % a −8 % en 500 (κ_v = 0,16/60): la cresta, de 470 a 530, dentro del arco.
    const StageAxis axis =
        load(stage_text("straight 300\narc 400 150\nstraight 300\n",
                        "pvi 0 0 0\npvi 500 40 60\npvi 1000 0 0\n", constant_bank(-0.02)));
    const ReferenceSpeedProfile p = ReferenceSpeedProfile::build(axis);
    const double kv = 0.16 / 60.0;
    const double f = grip_factor(car.mu, 0.02);
    const double expected = std::sqrt(kG * f / (1.0 / 150.0 + kv * f)); // 104,94 km/h
    const double separate = std::min(std::sqrt(kG * 150.0 * f), std::sqrt(kG / kv));
    const ReferenceCornerSpeed c = p.corner_speed(300.0, 700.0);
    MESSAGE("curva sobre cresta: ", c.local_min * 3.6, " km/h en s ", c.local_min_s, " (fórmula ",
            expected * 3.6, "; por separado ", separate * 3.6, "), nota ",
            grade_name(rally::sim::reference_grade(c.local_min, 0.0)));
    CHECK(std::abs(expected * 3.6 / 104.94 - 1.0) <= 0.001);
    CHECK(std::abs(c.local_min / expected - 1.0) <= 0.01);
    CHECK(std::abs(p.speed(500.0) / expected - 1.0) <= 0.01);
    CHECK(c.local_min_s >= 470.0);
    CHECK(c.local_min_s <= 530.0);
    CHECK(rally::sim::reference_grade(c.local_min, 0.0) == ReferenceGrade::G4);
}

TEST_CASE("reference speed: the bank guards give the floor and the top speed") {
    const ReferenceCar car;
    const std::string plan = "straight 100\narc 100 100\nstraight 100\n";
    // μ + tan θ ≤ 0: contraperalte del 80 % en una curva a derechas de R 100: no se puede girar.
    {
        const StageAxis axis = load(stage_text(plan, flat_profile(300.0), constant_bank(0.8)));
        const ReferenceSpeedProfile p = ReferenceSpeedProfile::build(axis);
        CHECK(p.local_limit(150.0) == car.min_speed);
        CHECK(p.speed(150.0) == car.min_speed);
        CHECK(p.reference_time() > 0.0);
        CHECK(std::isfinite(p.reference_time()));
    }
    // 1 − μ·tan θ ≤ 0: peralte a favor del 150 % (tan θ ≥ 1/0,72): lo sostiene todo.
    {
        const StageAxis axis = load(stage_text(plan, flat_profile(300.0), constant_bank(-1.5)));
        const ReferenceSpeedProfile p = ReferenceSpeedProfile::build(axis);
        CHECK(p.local_limit(150.0) == car.top_speed);
    }
}

TEST_CASE("reference speed: the local limit does not depend on the passes") {
    // Lo que necesita un límite que valga en los dos sentidos: v_lim sale igual con otra salida
    // (10 m antes: la salida tiene que quedar antes de s = 0), y v_ref cambia.
    const StageAxis axis = load(rally::tests::lazadas_stage_text());
    ReferenceCar moved;
    moved.start_s = -15.0;
    const ReferenceSpeedProfile a = ReferenceSpeedProfile::build(axis);
    const ReferenceSpeedProfile b = ReferenceSpeedProfile::build(axis, moved);
    REQUIRE(a.sample_count() == b.sample_count());
    int same_local = 0;
    int different_speed = 0;
    for (std::size_t i = 0; i < a.sample_count(); ++i) {
        same_local += same_bits(a.sample_local_limit(i), b.sample_local_limit(i)) ? 1 : 0;
        different_speed += same_bits(a.sample_speed(i), b.sample_speed(i)) ? 0 : 1;
    }
    CHECK(same_local == static_cast<int>(a.sample_count()));
    CHECK(different_speed > 100);
}

TEST_CASE("reference speed: grades follow the docs/01 scale") {
    CHECK(rally::sim::reference_grade(130.0 / 3.6, 0.0) == ReferenceGrade::G6);
    CHECK(rally::sim::reference_grade(129.9 / 3.6, 0.0) == ReferenceGrade::G5);
    CHECK(rally::sim::reference_grade(105.0 / 3.6, 0.0) == ReferenceGrade::G5);
    CHECK(rally::sim::reference_grade(104.9 / 3.6, 0.0) == ReferenceGrade::G4);
    CHECK(rally::sim::reference_grade(85.0 / 3.6, 0.0) == ReferenceGrade::G4);
    CHECK(rally::sim::reference_grade(84.9 / 3.6, 0.0) == ReferenceGrade::G3);
    CHECK(rally::sim::reference_grade(65.0 / 3.6, 0.0) == ReferenceGrade::G3);
    CHECK(rally::sim::reference_grade(64.9 / 3.6, 0.0) == ReferenceGrade::G2);
    CHECK(rally::sim::reference_grade(45.0 / 3.6, 0.0) == ReferenceGrade::G2);
    CHECK(rally::sim::reference_grade(44.9 / 3.6, 0.0) == ReferenceGrade::G1);
    CHECK(rally::sim::reference_grade(44.9 / 3.6, 135.001 * kDeg) == ReferenceGrade::Hairpin);
    CHECK(rally::sim::reference_grade(44.9 / 3.6, -135.001 * kDeg) == ReferenceGrade::Hairpin);
    CHECK(rally::sim::reference_grade(44.9 / 3.6, 134.999 * kDeg) == ReferenceGrade::G1);
    CHECK(rally::sim::reference_grade(45.0 / 3.6, 180.0 * kDeg) == ReferenceGrade::G2);
}

TEST_CASE("reference speed: lazadas grades, reference time, finish and no jumps") {
    const StageAxis axis = load(rally::tests::lazadas_stage_text());
    const ReferenceSpeedProfile p = ReferenceSpeedProfile::build(axis);
    // Los seis cambios de dirección de lazadas (game::direction_changes; los mismos de
    // tests/game/test_direction_changes.cpp), escritos desde la geometría del .stage.
    struct Row {
        double s_start;
        double s_end;
        double deg;
        ReferenceGrade expected;
        std::string sung; // lo que cantó Lucas en el lote 7 (pruebas del dial)
    };
    const Row rows[] = {
        {100.0, 250.0, 78.8, ReferenceGrade::G4, "6 izquierda"},
        {390.0, 520.0, -121.8, ReferenceGrade::G2, "2 izquierda"},
        {520.0, 650.0, 121.8, ReferenceGrade::G2, "1 izquierda"},
        {730.0, 758.85, 180.0, ReferenceGrade::Hairpin, "-"},
        {828.85, 857.70, -180.0, ReferenceGrade::Hairpin, "1 izquierda"},
        {907.70, 1027.70, 51.6, ReferenceGrade::G4, "-"},
    };
    int n = 0;
    for (const Row& r : rows) {
        ++n;
        const ReferenceCornerSpeed c = p.corner_speed(r.s_start, r.s_end);
        const ReferenceGrade g = rally::sim::reference_grade(c.local_min, r.deg * kDeg);
        const ReferenceGrade g_profile = rally::sim::reference_grade(c.profile_min, r.deg * kDeg);
        MESSAGE("cambio ", n, " (", r.s_start, "–", r.s_end, ", ", r.deg, "°): límite local ",
                c.local_min * 3.6, " km/h en s ", c.local_min_s, ", nota ", grade_name(g),
                "; mínima del perfil ", c.profile_min * 3.6, " km/h en s ", c.profile_min_s,
                " (nota ", grade_name(g_profile), "); cantó «", r.sung, "»");
        CHECK(g == r.expected);
        // El mínimo local puede caer entre dos muestras (en un break del eje), donde el perfil
        // solo está interpolado: en las horquillas, 0,5 % por debajo de la muestra más lenta.
        CHECK(c.profile_min <= c.local_min * 1.01);
    }
    MESSAGE("tiempo de referencia de lazadas: ", p.reference_time(),
            " s (conductor de test: 88,1 s)");
    CHECK(p.reference_time() < 88.1);
    CHECK(p.reference_time() > 30.0);
    CHECK(p.jumps().empty());
    // La frenada tras la meta no muerde dentro del tramo: ninguna muestra Braking en [L − 100, L].
    int braking = 0;
    for (std::size_t i = sample_at(p, axis.length() - 100.0); i <= sample_at(p, axis.length());
         ++i) {
        braking += p.sample_active_limit(i) == ReferenceLimit::Braking ? 1 : 0;
    }
    CHECK(braking == 0);
    for (std::size_t i = 0; i < p.sample_count(); ++i) {
        CHECK(p.sample_speed(i) <= p.sample_local_limit(i));
    }
}

TEST_CASE("reference speed: the profile is deterministic") {
    const StageAxis axis = load(rally::tests::lazadas_stage_text());
    const ReferenceSpeedProfile a = ReferenceSpeedProfile::build(axis);
    const ReferenceSpeedProfile b = ReferenceSpeedProfile::build(axis);
    char text[32];
    std::snprintf(text, sizeof text, "0x%016llx", static_cast<unsigned long long>(a.hash()));
    MESSAGE("hash del perfil de lazadas: ", std::string(text));
    CHECK(a.hash() == b.hash());
    CHECK(a.hash() == kExpectedLazadasReferenceHash);
    // lazadas_irregular tiene el mismo esqueleto (solo cambian el formato, el nombre y la capa):
    // el mismo perfil.
    const StageAxis irregular = load(rally::tests::lazadas_irregular_stage_text());
    CHECK(ReferenceSpeedProfile::build(irregular).hash() == a.hash());
}

TEST_CASE("reference speed: queries do not allocate") {
    const StageAxis axis = load(rally::tests::lazadas_stage_text());
    const ReferenceSpeedProfile p = ReferenceSpeedProfile::build(axis);
    const std::uint64_t before = rally::tests::global_new_count();
    double sum = 0.0;
    for (int k = 0; k < 100000; ++k) {
        const double s = -30.0 + 0.0147 * static_cast<double>(k);
        sum += p.speed(s) + p.local_limit(s) + static_cast<double>(p.active_limit(s));
    }
    for (int k = 0; k < 100; ++k) {
        sum += p.corner_speed(100.0 + k, 250.0 + k).local_min;
    }
    CHECK(rally::tests::global_new_count() == before);
    CHECK(sum > 0.0);
}

TEST_CASE("reference speed: build cost for lazadas and a 30 km stage") {
    const StageAxis lazadas = load(rally::tests::lazadas_stage_text());
    const StageAxis long_stage = load(rally::tests::synthetic_stage_30km());
    using Clock = std::chrono::steady_clock;
    const auto t0 = Clock::now();
    const ReferenceSpeedProfile a = ReferenceSpeedProfile::build(lazadas);
    const auto t1 = Clock::now();
    const ReferenceSpeedProfile b = ReferenceSpeedProfile::build(long_stage);
    const auto t2 = Clock::now();
    const double ms_a = std::chrono::duration<double, std::milli>(t1 - t0).count();
    const double ms_b = std::chrono::duration<double, std::milli>(t2 - t1).count();
    // Por muestra: v_ref y v_lim (double) y el límite activo (1 byte).
    const double bytes = 17.0;
    MESSAGE("lazadas: ", ms_a, " ms, ", a.sample_count(), " muestras (",
            bytes * static_cast<double>(a.sample_count()) / 1024.0, " KiB), tiempo ",
            a.reference_time(), " s; 30 km (", long_stage.length(), " m): ", ms_b, " ms, ",
            b.sample_count(), " muestras (",
            bytes * static_cast<double>(b.sample_count()) / (1024.0 * 1024.0), " MiB), tiempo ",
            b.reference_time(), " s, ", b.jumps().size(), " saltos");
    CHECK(a.sample_count() > 0);
    CHECK(b.sample_count() > a.sample_count());
}
