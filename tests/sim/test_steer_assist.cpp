#include "car_worlds.h"
#include "sim/input_smoothing.h"
#include "sim/steer_assist.h"

#include <doctest/doctest.h>

#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <string>

using rally::sim::CarData;
using rally::sim::clip_steer;
using rally::sim::kAxisMax;
using rally::sim::kSteerLeft;
using rally::sim::kSteerRight;
using rally::sim::SteerAssistInput;
using rally::sim::SteerContext;
using rally::sim::SteerSide;
using rally::sim::Surface;

namespace {

constexpr double kPi = 3.14159265358979323846;

float deg(double degrees) { return static_cast<float>(degrees * kPi / 180.0); }

float tan_peak(Surface surface) {
    return rally::tests::reference_car().tire(surface).tan_alpha_peak;
}

float mu_peak(Surface surface) { return rally::tests::reference_car().tire(surface).mu_peak; }

constexpr double kGravity = 9.81; // la de steer_assist.cpp

// Coche en recta, hacia delante a `kmh`, con las cuatro ruedas cargadas sobre `surface` y las
// velocidades en las ruedas a `front_angle` (delanteras) y `rear_angle` (eje trasero).
SteerAssistInput driving(double kmh, Surface surface, float front_angle = 0.0f,
                         float rear_angle = 0.0f) {
    SteerAssistInput in;
    in.speed = static_cast<float>(kmh / 3.6);
    in.forward_speed = in.speed;
    in.side[kSteerRight] = SteerSide{true, true, front_angle, tan_peak(surface), mu_peak(surface)};
    in.side[kSteerLeft] = SteerSide{true, true, front_angle, tan_peak(surface), mu_peak(surface)};
    in.rear_loaded = true;
    in.rear_vel_angle = rear_angle;
    in.rear_tan_alpha_peak = tan_peak(surface);
    return in;
}

// La cuenta de steer_assist.cpp: dirección en [0, 1] → unidades de eje, al más cercano.
std::int32_t axis_units(float axis) {
    return static_cast<std::int32_t>(std::floor(axis * static_cast<float>(kAxisMax) + 0.5f));
}

// Ángulo de la rueda exterior con el tope `limit` (unidades de eje).
double outer_angle(const CarData& car, std::int32_t limit) {
    return rally::sim::wheel_angle_for_axis(car, static_cast<float>(limit) / kAxisMax, true);
}

// manejo-1 (revisión de la tarea, cambio 6): la rejilla de entradas por encima de la banda nueva
// (50, 77 y 100 km/h; asfalto y grava; δ_vel delantero −3°, 0° y +4°; trasera con agarre o
// deslizando a cada lado; y marcha atrás, hacia atrás y en el aire), y las salidas de la ayuda de
// antes de manejo-1 en cada una, guardadas como constantes (generadas con la steer_context de
// antes de cambiarla).
struct GridOutput {
    bool active;
    bool rear_sliding;
    std::int32_t right_max;
    std::int32_t left_max;
};

constexpr int kGridSize = 3 * 2 * 6;

constexpr std::array<GridOutput, kGridSize> kGridBefore = {{
    {true, false, 4455, 11452},  {true, false, 7907, 7907},   {true, false, 12654, 3325},
    {true, true, 32767, 0},      {true, true, 0, 32767},      {false, false, 32767, 32767},
    {true, false, 12654, 20064}, {true, false, 16318, 16318}, {true, false, 21331, 11452},
    {true, true, 32767, 2206},   {true, true, 2206, 32767},   {false, false, 32767, 32767},
    {true, false, 4455, 11452},  {true, false, 7907, 7907},   {true, false, 12654, 3325},
    {true, true, 32767, 0},      {true, true, 0, 32767},      {false, false, 32767, 32767},
    {true, false, 12654, 20064}, {true, false, 16318, 16318}, {true, false, 21331, 11452},
    {true, true, 32767, 2206},   {true, true, 2206, 32767},   {false, false, 32767, 32767},
    {true, false, 4455, 11452},  {true, false, 7907, 7907},   {true, false, 12654, 3325},
    {true, true, 32767, 0},      {true, true, 0, 32767},      {false, false, 32767, 32767},
    {true, false, 12654, 20064}, {true, false, 16318, 16318}, {true, false, 21331, 11452},
    {true, true, 32767, 2206},   {true, true, 2206, 32767},   {false, false, 32767, 32767},
}};

SteerAssistInput grid_input(int index) {
    constexpr std::array<double, 3> kSpeeds = {50.0, 77.0, 100.0};
    constexpr std::array<Surface, 2> kSurfaces = {Surface::Asphalt, Surface::Gravel};
    const double kmh = kSpeeds[static_cast<std::size_t>(index / 12)];
    const Surface surface = kSurfaces[static_cast<std::size_t>((index / 6) % 2)];
    const int kind = index % 6;
    // 0–2: δ_vel delantero −3°, 0°, +4° con la trasera con agarre; 3: trasera deslizando a la
    // derecha; 4: a la izquierda; 5: los tres casos sin recorte (según el índice de velocidad).
    constexpr std::array<double, 3> kFront = {-3.0, 0.0, 4.0};
    SteerAssistInput in;
    if (kind < 3) {
        in = driving(kmh, surface, deg(kFront[static_cast<std::size_t>(kind)]), deg(-1.0));
    } else if (kind == 3) {
        in = driving(kmh, surface, deg(12.0), deg(20.0));
    } else if (kind == 4) {
        in = driving(kmh, surface, deg(-12.0), deg(-20.0));
    } else {
        in = driving(kmh, surface, deg(2.0));
        const int special = index / 12;
        if (special == 0) {
            in.reverse = true;
        } else if (special == 1) {
            in.forward_speed = -in.speed;
        } else {
            in.side[kSteerRight].loaded = false;
            in.side[kSteerLeft].loaded = false;
        }
    }
    return in;
}

} // namespace

// Criterio 4 de la parte 3: desde 50 km/h, con cualquier guiñada (0, ±0,3 y ±1,0 rad/s) y
// cualquier freno de mano (0, 0,5 y 1), la salida es la de antes, bit a bit.
TEST_CASE("steer assist: above the band the output is the one before manejo-1 bit for bit") {
    const CarData& car = rally::tests::reference_car();
    int compared = 0;
    for (int i = 0; i < kGridSize; ++i) {
        const GridOutput& before = kGridBefore[static_cast<std::size_t>(i)];
        for (const float yaw : {0.0f, 0.3f, -0.3f, 1.0f, -1.0f}) {
            for (const float handbrake : {0.0f, 0.5f, 1.0f}) {
                SteerAssistInput in = grid_input(i);
                in.yaw_rate = yaw;
                in.handbrake = handbrake;
                const SteerContext ctx = rally::sim::steer_context(in, car, true);
                INFO("caso ", i, ", guiñada ", yaw, ", freno de mano ", handbrake);
                CHECK(ctx.active == before.active);
                CHECK(ctx.rear_sliding == before.rear_sliding);
                CHECK(ctx.right_max == before.right_max);
                CHECK(ctx.left_max == before.left_max);
                ++compared;
            }
        }
    }
    CHECK(compared == kGridSize * 15);
}

TEST_CASE("steer assist: the Ackermann inverse round-trips the outer wheel angle") {
    const CarData& car = rally::tests::reference_car();
    const float outer_max = rally::sim::wheel_angle_for_axis(car, 1.0f, true);
    CHECK(outer_max == doctest::Approx(deg(26.7719)).epsilon(1.0e-4));
    for (const double angle : {0.5, 1.0, 7.0, 14.0, 20.0, 26.0}) {
        INFO(angle, "°");
        const float axis = rally::sim::axis_for_wheel_angle(car, deg(angle), true);
        CHECK(std::abs(rally::sim::wheel_angle_for_axis(car, axis, true) - deg(angle)) < 1.0e-6f);
        // La interior es lineal.
        const float inner_axis = rally::sim::axis_for_wheel_angle(car, deg(angle), false);
        CHECK(inner_axis == doctest::Approx(deg(angle) / car.max_steer));
    }
    CHECK(rally::sim::axis_for_wheel_angle(car, 0.0f, true) == 0.0f);
    CHECK(rally::sim::axis_for_wheel_angle(car, -0.1f, true) == 0.0f);
    CHECK(rally::sim::axis_for_wheel_angle(car, outer_max + 0.01f, true) == 1.0f);
}

TEST_CASE("steer assist: switched off or below 25 km/h it never clips") {
    const CarData& car = rally::tests::reference_car();
    for (const double kmh : {10.0, 60.0, 100.0}) {
        INFO(kmh, " km/h");
        const SteerContext off =
            rally::sim::steer_context(driving(kmh, Surface::Asphalt), car, false);
        CHECK_FALSE(off.active);
        CHECK(off.right_max == kAxisMax);
        CHECK(off.left_max == kAxisMax);
        CHECK(clip_steer(kAxisMax, off) == kAxisMax);
        CHECK(clip_steer(-kAxisMax, off) == -kAxisMax);
    }
    for (const double kmh : {10.0, 24.9}) {
        const SteerContext slow =
            rally::sim::steer_context(driving(kmh, Surface::Asphalt), car, true);
        CHECK_FALSE(slow.active);
        CHECK(slow.right_max == kAxisMax);
        CHECK(slow.left_max == kAxisMax);
        CHECK(slow.speed == doctest::Approx(kmh / 3.6));
    }
}

TEST_CASE("steer assist: at speed in a straight line the outer wheel stops at the peak slip "
          "angle") {
    const CarData& car = rally::tests::reference_car();
    for (const Surface surface : {Surface::Asphalt, Surface::Gravel}) {
        const double peak = surface == Surface::Asphalt ? 7.0 : 14.0;
        for (const double kmh : {60.0, 100.0}) {
            INFO(rally::sim::surface_name(surface), " a ", kmh, " km/h");
            const SteerContext ctx = rally::sim::steer_context(driving(kmh, surface), car, true);
            CHECK(ctx.active);
            CHECK_FALSE(ctx.rear_sliding);
            // Medio paso del eje son 8e-6 rad en la exterior.
            CHECK(std::abs(outer_angle(car, ctx.right_max) - deg(peak)) < 1.0e-5);
            CHECK(ctx.left_max == ctx.right_max);
            CHECK(clip_steer(kAxisMax, ctx) == ctx.right_max);
            CHECK(clip_steer(-kAxisMax, ctx) == -ctx.left_max);
            // Lo que pide el jugador por dentro de la ventana pasa tal cual.
            CHECK(clip_steer(ctx.right_max / 2, ctx) == ctx.right_max / 2);
        }
    }
}

// manejo-1 (lote 10): la banda pasa de 15–30 a 25–50 km/h. Sin guiñada ni freno de mano, la
// mezcla es la de antes (lineal) en la banda nueva.
TEST_CASE("steer assist: from 25 to 50 km/h without yaw or handbrake the limit blends linearly "
          "with full lock") {
    const CarData& car = rally::tests::reference_car();
    const SteerContext full = rally::sim::steer_context(driving(60.0, Surface::Asphalt), car, true);
    const SteerContext mid = rally::sim::steer_context(driving(37.5, Surface::Asphalt), car, true);
    CHECK(mid.active);
    const auto half_way = static_cast<std::int32_t>(std::floor(
        static_cast<float>(kAxisMax) +
        0.5f * (static_cast<float>(full.right_max) - static_cast<float>(kAxisMax)) + 0.5f));
    CHECK(mid.right_max == half_way);
    CHECK(mid.left_max == half_way);
    const SteerContext start =
        rally::sim::steer_context(driving(25.0, Surface::Asphalt), car, true);
    CHECK(start.right_max == kAxisMax);
    const SteerContext end = rally::sim::steer_context(driving(50.0, Surface::Asphalt), car, true);
    CHECK(end.right_max == full.right_max);
}

namespace {

// El tope de la mezcla con la fracción `fraction` (la cuenta de steer_assist.cpp).
std::int32_t blended(float fraction, std::int32_t limit) {
    const float full = static_cast<float>(kAxisMax);
    return static_cast<std::int32_t>(
        std::floor(full + fraction * (static_cast<float>(limit) - full) + 0.5f));
}

// Guiñada (rad/s, + derecha) con la que el alivio por guiñada llega a `r` a `kmh` sobre
// `surface`: r = G·guiñada·v/(μ·g), G = kAssistYawReliefGain.
float yaw_for_relief(double r, double kmh, Surface surface) {
    return static_cast<float>(r * mu_peak(surface) * kGravity /
                              (static_cast<double>(rally::sim::kAssistYawReliefGain) * kmh / 3.6));
}

} // namespace

// manejo-1, parte 3: alivio dentro de la banda. A media banda (t = 0,5), con la guiñada hacia
// ese lado de 1/G de la del agarre (o más; G = kAssistYawReliefGain) o el freno de mano a fondo, la
// fracción es t⁴ = 0,0625; la guiñada hacia el otro lado no alivia; el tope crece de forma monótona
// con la guiñada; el freno de mano a medias deja la mezcla de r = 0,5.
TEST_CASE("steer assist: in the band yaw toward the side or the handbrake give back lock") {
    const CarData& car = rally::tests::reference_car();
    for (const Surface surface : {Surface::Asphalt, Surface::Gravel}) {
        INFO(rally::sim::surface_name(surface));
        const SteerContext full = rally::sim::steer_context(driving(60.0, surface), car, true);
        const std::int32_t limit = full.right_max;
        REQUIRE(limit < kAxisMax);
        const SteerContext plain = rally::sim::steer_context(driving(37.5, surface), car, true);
        CHECK(plain.right_max == blended(0.5f, limit));

        // Guiñada a la derecha de 1/G de la del agarre: la derecha, t⁴; la izquierda, igual.
        SteerAssistInput in = driving(37.5, surface);
        in.yaw_rate = yaw_for_relief(1.0, 37.5, surface) * 1.01f;
        const SteerContext yawing = rally::sim::steer_context(in, car, true);
        CHECK(yawing.active);
        CHECK(yawing.right_max == blended(0.0625f, limit));
        CHECK(yawing.left_max == plain.left_max);
        // Y al revés.
        in.yaw_rate = -in.yaw_rate;
        const SteerContext mirrored = rally::sim::steer_context(in, car, true);
        CHECK(mirrored.left_max == blended(0.0625f, limit));
        CHECK(mirrored.right_max == plain.right_max);

        // Freno de mano a fondo, sin guiñada: los dos lados, t⁴. A medias, r = 0,5.
        in = driving(37.5, surface);
        in.handbrake = 1.0f;
        const SteerContext handbrake = rally::sim::steer_context(in, car, true);
        CHECK(handbrake.right_max == blended(0.0625f, limit));
        CHECK(handbrake.left_max == blended(0.0625f, limit));
        in.handbrake = 0.5f;
        const SteerContext half = rally::sim::steer_context(in, car, true);
        CHECK(half.right_max == blended(0.5f * 0.5f + 0.5f * 0.0625f, limit));

        // Monótono con la guiñada hacia ese lado, de 0 a más que el alivio entero.
        std::int32_t previous = plain.right_max;
        for (int k = 1; k <= 12; ++k) {
            in = driving(37.5, surface);
            in.yaw_rate = yaw_for_relief(0.1 * k, 37.5, surface);
            const std::int32_t now = rally::sim::steer_context(in, car, true).right_max;
            CHECK(now >= previous);
            previous = now;
        }
        CHECK(previous == blended(0.0625f, limit));

        // Al principio de la banda (t = 0) no recorta con o sin alivio; al final (50 km/h) es la
        // ventana entera con o sin alivio: continuo en los dos bordes.
        for (const double kmh : {25.0, 50.0}) {
            SteerAssistInput edge = driving(kmh, surface);
            const SteerContext base = rally::sim::steer_context(edge, car, true);
            edge.handbrake = 1.0f;
            edge.yaw_rate = 2.0f;
            const SteerContext relieved = rally::sim::steer_context(edge, car, true);
            CHECK(relieved.right_max == base.right_max);
            CHECK(relieved.left_max == base.left_max);
        }

        // Sin agarre en la superficie (μ = 0) no hay NaN: la guiñada hacia ese lado alivia del
        // todo y la otra nada.
        in = driving(37.5, surface);
        in.side[kSteerRight].mu_peak = 0.0f;
        in.side[kSteerLeft].mu_peak = 0.0f;
        in.yaw_rate = 0.1f;
        const SteerContext no_mu = rally::sim::steer_context(in, car, true);
        CHECK(no_mu.right_max == blended(0.0625f, limit));
        CHECK(no_mu.left_max == plain.left_max);
    }
}

// manejo-1, parte 3 (criterio 5): las invariantes de la ayuda con el alivio. Por la banda y por
// encima, con guiñada y freno de mano: los topes en [0, kAxisMax]; nunca da más de lo pedido ni
// cruza el 0; el contravolante (trasera deslizando hacia ese lado) no recorta; marcha atrás,
// hacia atrás y en el aire, giro completo.
TEST_CASE("steer assist: with the relief it never gives more than asked nor crosses zero") {
    const CarData& car = rally::tests::reference_car();
    int cases = 0;
    for (const Surface surface : {Surface::Asphalt, Surface::Gravel}) {
        for (const double kmh : {25.1, 30.0, 37.5, 45.0, 49.9, 60.0}) {
            for (const double front : {-12.0, -3.0, 0.0, 4.0, 12.0}) {
                for (const double rear : {-20.0, -1.0, 20.0}) {
                    for (const float yaw : {-1.0f, -0.3f, 0.0f, 0.3f, 1.0f}) {
                        for (const float handbrake : {0.0f, 0.5f, 1.0f}) {
                            SteerAssistInput in = driving(kmh, surface, deg(front), deg(rear));
                            in.yaw_rate = yaw;
                            in.handbrake = handbrake;
                            const SteerContext ctx = rally::sim::steer_context(in, car, true);
                            INFO(rally::sim::surface_name(surface), " ", kmh, " km/h, δ ", front,
                                 "° / ", rear, "°, guiñada ", yaw, ", freno de mano ", handbrake);
                            CHECK(ctx.active);
                            CHECK(ctx.right_max >= 0);
                            CHECK(ctx.right_max <= kAxisMax);
                            CHECK(ctx.left_max >= 0);
                            CHECK(ctx.left_max <= kAxisMax);
                            if (ctx.rear_sliding) {
                                CHECK((rear > 0.0 ? ctx.right_max : ctx.left_max) == kAxisMax);
                            }
                            for (const std::int32_t target : std::array<std::int32_t, 7>{
                                     -kAxisMax, -kAxisMax / 3, -1, 0, 1, kAxisMax / 3, kAxisMax}) {
                                const std::int32_t out = clip_steer(target, ctx);
                                CHECK(std::abs(out) <= std::abs(target));
                                CHECK(static_cast<std::int64_t>(out) * target >= 0);
                            }
                            for (int special = 0; special < 3; ++special) {
                                SteerAssistInput none = in;
                                if (special == 0) {
                                    none.reverse = true;
                                } else if (special == 1) {
                                    none.forward_speed = -none.speed;
                                } else {
                                    none.side[kSteerRight].loaded = false;
                                    none.side[kSteerLeft].loaded = false;
                                }
                                const SteerContext free =
                                    rally::sim::steer_context(none, car, true);
                                CHECK_FALSE(free.active);
                                CHECK(free.right_max == kAxisMax);
                                CHECK(free.left_max == kAxisMax);
                            }
                            ++cases;
                        }
                    }
                }
            }
        }
    }
    CHECK(cases == 2 * 6 * 5 * 3 * 5 * 3);
}

TEST_CASE("steer assist: the window follows the front velocity and never turns the wheels on its "
          "own") {
    const CarData& car = rally::tests::reference_car();
    // Giro a la derecha con agarre: la velocidad en las delanteras va 2° a la derecha. El borde
    // derecho pasa a 9° y el izquierdo a 5°.
    const SteerContext grip =
        rally::sim::steer_context(driving(60.0, Surface::Asphalt, deg(2.0), deg(-3.0)), car, true);
    CHECK_FALSE(grip.rear_sliding);
    CHECK(std::abs(outer_angle(car, grip.right_max) - deg(9.0)) < 1.0e-5);
    CHECK(std::abs(outer_angle(car, grip.left_max) - deg(5.0)) < 1.0e-5);

    // Volante centrado en pleno derrape: 0, la ayuda no contravolantea sola.
    const SteerContext drift = rally::sim::steer_context(
        driving(60.0, Surface::Gravel, deg(-20.0), deg(-25.0)), car, true);
    CHECK(drift.rear_sliding);
    CHECK(clip_steer(0, drift) == 0);

    // Sobreviraje con la entrada hacia dentro: la ventana entera queda al otro lado del 0 (borde
    // derecho −10° + 7° = −3°) y la regla da 0.
    const SteerContext inward = rally::sim::steer_context(
        driving(60.0, Surface::Asphalt, deg(-10.0), deg(-4.0)), car, true);
    CHECK_FALSE(inward.rear_sliding);
    CHECK(inward.right_max == 0);
    CHECK(clip_steer(kAxisMax, inward) == 0);
    CHECK(clip_steer(500, inward) == 0);
}

TEST_CASE("steer assist: full countersteer gives full lock only with the rear past its peak") {
    const CarData& car = rally::tests::reference_car();
    // Sobreviraje girando a la derecha: la trasera se va a la izquierda (δ_vel,tras < 0) y las
    // delanteras también llevan la velocidad a la izquierda (−12°).
    SteerAssistInput in = driving(60.0, Surface::Asphalt, deg(-12.0), deg(-20.0));
    const SteerContext sliding = rally::sim::steer_context(in, car, true);
    CHECK(sliding.active);
    CHECK(sliding.rear_sliding);
    CHECK(sliding.left_max == kAxisMax);
    CHECK(clip_steer(-kAxisMax, sliding) == -kAxisMax);
    // Hacia dentro sigue recortando (borde −12° + 7° < 0).
    CHECK(sliding.right_max == 0);

    // La misma entrada con la trasera por debajo de su pico (5° < 7°): es un giro a la izquierda
    // como otro cualquiera y recibe su ventana: borde −12° − 7° = 19° hacia la izquierda.
    in.rear_vel_angle = deg(-5.0);
    const SteerContext grip = rally::sim::steer_context(in, car, true);
    CHECK_FALSE(grip.rear_sliding);
    CHECK(grip.left_max == axis_units(rally::sim::axis_for_wheel_angle(car, deg(19.0), true)));
    CHECK(clip_steer(-kAxisMax, grip) == -grip.left_max);

    // Con la trasera hacia la derecha, el contravolante es hacia la derecha.
    in = driving(60.0, Surface::Asphalt, deg(12.0), deg(20.0));
    const SteerContext mirrored = rally::sim::steer_context(in, car, true);
    CHECK(mirrored.rear_sliding);
    CHECK(mirrored.right_max == kAxisMax);
    CHECK(mirrored.left_max == 0);

    // Traseras sin carga: no desliza, aunque el ángulo sea grande.
    in.rear_loaded = false;
    const SteerContext unloaded = rally::sim::steer_context(in, car, true);
    CHECK_FALSE(unloaded.rear_sliding);
    CHECK(unloaded.right_max < kAxisMax);
}

TEST_CASE("steer assist: reverse, backwards motion and both front wheels in the air give full "
          "lock") {
    const CarData& car = rally::tests::reference_car();
    SteerAssistInput reverse = driving(60.0, Surface::Asphalt);
    reverse.reverse = true;
    const SteerContext r = rally::sim::steer_context(reverse, car, true);
    CHECK_FALSE(r.active);
    CHECK(r.right_max == kAxisMax);
    CHECK(r.left_max == kAxisMax);

    SteerAssistInput backwards = driving(60.0, Surface::Asphalt);
    backwards.forward_speed = -backwards.speed;
    CHECK(rally::sim::steer_context(backwards, car, true).right_max == kAxisMax);

    SteerAssistInput air = driving(60.0, Surface::Asphalt);
    air.side[kSteerRight].loaded = false;
    air.side[kSteerLeft].loaded = false;
    const SteerContext flying = rally::sim::steer_context(air, car, true);
    CHECK_FALSE(flying.active);
    CHECK(flying.right_max == kAxisMax);
    CHECK(flying.left_max == kAxisMax);

    // Con la exterior en el aire, decide la interior con su propia relación (lineal).
    SteerAssistInput one = driving(60.0, Surface::Asphalt);
    one.side[kSteerRight].outer = false;
    const SteerContext inner = rally::sim::steer_context(one, car, true);
    CHECK(inner.active);
    CHECK(inner.right_max == axis_units(deg(7.0) / car.max_steer));
}
