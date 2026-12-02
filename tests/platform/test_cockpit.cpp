// Interior provisional (tarea 2.7): lo que se ve desde el asiento con las medidas del 205 y el
// ángulo del volante.

#include "io/recording.h"
#include "platform/cockpit.h"
#include "sim/car_data.h"

#include <doctest/doctest.h>

#include <cmath>
#include <string>
#include <vector>

using rally::platform::project_from_eye;
using rally::platform::ScreenFraction;

namespace {

constexpr double kPi = 3.14159265358979323846;
constexpr double kFovY = 55.0 * kPi / 180.0; // decisión cerrada: 55° vertical fijos
constexpr double kAspect = 16.0 / 9.0;

const rally::sim::CarData& car_205() {
    static const rally::sim::CarData car = [] {
        std::string text;
        std::string error;
        REQUIRE(rally::io::read_file(RALLY_SOURCE_DIR "/data/cars/mid_awd_turbo.car", text, error));
        return rally::sim::load_car_or_abort(text, "mid_awd_turbo", rally::sim::CarKeys::Full);
    }();
    return car;
}

ScreenFraction see(double ahead, double right, double up) {
    return project_from_eye(ahead, right, up, kFovY, kAspect);
}

} // namespace

TEST_CASE("cockpit: from the seat the roof, dash and pillars cover what the plan says") {
    const rally::sim::CockpitData& k = car_205().cockpit;
    // Techo: el borde superior del parabrisas a +15,3°: el 23,8 % de arriba de la imagen.
    const ScreenFraction roof = see(k.windshield_top_ahead, 0.0, k.windshield_top_above);
    MESSAGE("techo: ", roof.y * 100.0, " % de arriba");
    CHECK(roof.y == doctest::Approx(0.238).epsilon(0.005 / 0.238));
    // Salpicadero: la base a −23,2°: el 8,8 % de abajo.
    const ScreenFraction dash = see(k.windshield_base_ahead, 0.0, -k.windshield_base_below);
    MESSAGE("salpicadero: ", (1.0 - dash.y) * 100.0, " % de abajo");
    CHECK(1.0 - dash.y == doctest::Approx(0.088).epsilon(0.005 / 0.088));
    // Montante izquierdo en la base: a 19,7°, a ~31 % del ancho desde el borde izquierdo.
    const ScreenFraction left_base =
        see(k.windshield_base_ahead, -k.pillar_left, -k.windshield_base_below);
    MESSAGE("montante izquierdo (base): ", left_base.x * 100.0, " % del ancho");
    CHECK(left_base.x == doctest::Approx(0.307).epsilon(0.005 / 0.307));
    // Montante derecho: fuera de la imagen (≥ 56°), en la base y arriba.
    const double inner_right = k.pillar_right - 0.5 * k.pillar_width;
    CHECK(see(k.windshield_base_ahead, inner_right, -k.windshield_base_below).x > 1.0);
    CHECK(see(k.windshield_top_ahead, inner_right, k.windshield_top_above).x > 1.0);
    // Volante: el borde superior del aro (inclinado, más cerca del ojo) se ve.
    const double r = 0.5 * k.wheel_diameter;
    const double top_ahead = k.wheel_ahead - r * std::sin(k.wheel_tilt);
    const double top_up = -k.wheel_center_below + r * std::cos(k.wheel_tilt);
    const ScreenFraction wheel_top = see(top_ahead, 0.0, top_up);
    MESSAGE("borde superior del volante: ", (1.0 - wheel_top.y) * 100.0, " % de abajo");
    CHECK(wheel_top.y < 1.0);
    CHECK(wheel_top.y > 0.9);
    // Pantalla: entera dentro de la imagen y por encima del volante.
    const ScreenFraction display_bottom =
        see(k.display_ahead, k.display_right, -k.display_below - 0.5 * k.display_height);
    CHECK(display_bottom.y < wheel_top.y);
}

TEST_CASE("cockpit: the steering wheel turns 13 times the inner wheel angle") {
    const rally::sim::CarData& car = car_205();
    for (const float steer : {-1.0f, -0.5f, 0.0f, 0.37f, 1.0f}) {
        const double expected_deg = steer * 30.0 * 13.0;
        const double got_deg = rally::platform::steering_wheel_angle(steer, car) * 180.0 / kPi;
        CAPTURE(steer);
        CHECK(std::abs(got_deg - expected_deg) < 0.1);
    }
    MESSAGE("a fondo: ", rally::platform::steering_wheel_angle(1.0f, car) * 180.0 / kPi, "°");
}

TEST_CASE("cockpit: the interior is a few hundred triangles") {
    const rally::sim::CarData& car = car_205();
    std::vector<rally::platform::CockpitTri> tris = rally::platform::build_cockpit(car);
    const std::size_t fixed = tris.size();
    rally::platform::append_steering_wheel(tris, car, 0.3);
    rally::platform::CockpitDisplay display;
    display.gear = 3;
    display.rpm_fraction = 0.9f;
    display.red_fraction = 0.85f;
    display.boost_fraction = 0.5f;
    rally::platform::append_display(tris, car, display);
    MESSAGE("triángulos: ", fixed, " fijos y ", tris.size() - fixed, " del volante y la pantalla");
    CHECK(tris.size() < 400);
    // Todos los vértices, a menos de 2 m del ojo (la esquina de la puerta con el suelo, a ~1,5).
    const rally::platform::Vec3d eye = rally::platform::cockpit_point(car, 0.0, 0.0, 0.0);
    for (const rally::platform::CockpitTri& t : tris) {
        for (const rally::platform::Vec3f& v : {t.a, t.b, t.c}) {
            const double d = std::hypot(v.x - eye.x, v.y - eye.y, v.z - eye.z);
            REQUIRE(d < 2.0);
        }
    }
}

TEST_CASE("cockpit: the neutral warning needs N, more than 5 km/h and the throttle") {
    using namespace rally::platform;
    const double kmh = 1.0 / 3.6;
    CHECK(neutral_warning(0, 6.0 * kmh, 0.5f, false));
    CHECK_FALSE(neutral_warning(0, 5.0 * kmh, 0.5f, false)); // «>» estricto
    CHECK_FALSE(neutral_warning(0, 4.0 * kmh, 1.0f, false));
    CHECK_FALSE(neutral_warning(0, 60.0 * kmh, 0.0f, false)); // sin gas
    CHECK_FALSE(neutral_warning(0, 60.0 * kmh, kNeutralWarnThrottle, false));
    CHECK_FALSE(neutral_warning(0, 20.0 * kmh, 1.0f, true)); // cambiando de marcha
    for (const int gear : {-1, 1, 2, 5}) {
        CHECK_FALSE(neutral_warning(gear, 60.0 * kmh, 1.0f, false));
    }
}

TEST_CASE("cockpit: the neutral blink runs at 4 Hz in sim steps, starts lit and rests lit") {
    using namespace rally::platform;
    static_assert(kNeutralBlinkHalfPeriodSteps * 2 * 4 == 240, "4 Hz a 240 pasos por segundo");
    NeutralBlink b;
    CHECK(b.visible(false, 1000, false)); // sin aviso: encendida
    CHECK(b.visible(true, 1000, false));  // empieza encendida
    CHECK(b.visible(true, 1029, false));
    CHECK_FALSE(b.visible(true, 1030, false));
    CHECK_FALSE(b.visible(true, 1059, false));
    CHECK(b.visible(true, 1060, false)); // periodo de 60 pasos = 0,25 s
    int on = 0;
    for (int i = 0; i < 240; ++i) {
        on += b.visible(true, 1000 + i, false) ? 1 : 0;
    }
    CHECK(on == 120); // la mitad del tiempo, exacta
    CHECK_FALSE(b.visible(true, 1030, false));
    CHECK(b.visible(true, 1030, true)); // en pausa, encendida
    CHECK(b.visible(false, 1100, false));
    CHECK(b.visible(true, 5000, false)); // un aviso nuevo empieza encendido
    CHECK_FALSE(b.visible(true, 5030, false));
    b.reset(); // recolocar o mundo nuevo: vuelve a empezar
    CHECK(b.visible(true, 5031, false));
    // Mismo resultado a cualquier ritmo de fotogramas: solo depende del paso.
    NeutralBlink x;
    NeutralBlink y;
    for (int step = 0; step < 600; ++step) {
        const bool vx = x.visible(true, step, false);
        if (step % 8 == 0) { // el otro solo mira 1 de cada 8
            CHECK(y.visible(true, step, false) == vx);
        }
    }
}

TEST_CASE("cockpit: a hidden gear lights no segment of the gear display") {
    const rally::sim::CarData& car = car_205();
    const auto lit = [&car](bool visible) {
        std::vector<rally::platform::CockpitTri> tris;
        rally::platform::CockpitDisplay display;
        display.gear = 0; // N
        display.gear_visible = visible;
        display.rpm_fraction = 0.0f;
        display.boost_fraction = 0.0f;
        rally::platform::append_display(tris, car, display);
        int count = 0;
        for (const rally::platform::CockpitTri& t : tris) {
            count += t.color.r == 255 && t.color.g == 170 && t.color.b == 40 ? 1 : 0;
        }
        return count;
    };
    CHECK(lit(true) > 0);
    CHECK(lit(false) == 0);
    // Apagar es cambiar de color: los mismos triángulos.
    const auto count = [&car](bool visible) {
        std::vector<rally::platform::CockpitTri> tris;
        rally::platform::CockpitDisplay display;
        display.gear_visible = visible;
        rally::platform::append_display(tris, car, display);
        return tris.size();
    };
    CHECK(count(true) == count(false));
}
