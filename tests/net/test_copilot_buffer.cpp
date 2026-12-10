// El copiloto de verdad (ENet por 127.0.0.1): modo del búfer, red simulada, valor fijo y
// limitador, con el tiempo del test como now_s (lote 10, red-casas).

#include "car_worlds.h"
#include "net/copilot.h"
#include "net/host.h"
#include "pump.h"
#include "sim/jolt_runtime.h"
#include "sim/sim_world.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <string>
#include <thread>

TEST_CASE("net_copilot_buffer: the buffer follows the measure, the fixed value and the limiter") {
    using namespace rally::net;
    using rally::tests::pump;
    using rally::tests::wall_seconds;
    const rally::sim::JoltRuntime runtime;
    Host host;
    std::string error;
    REQUIRE_MESSAGE(host.start(0, error), error);
    Copilot copilot;
    REQUIRE_MESSAGE(copilot.connect("127.0.0.1", host.port(), error), error);
    REQUIRE(pump(&host, {&copilot},
                 [&] { return host.copilot_connected() && copilot.stats().connected; }));
    host.set_world("mundo", "coche", 1);
    REQUIRE(pump(&host, {&copilot}, [&] { return copilot.take_world().has_value(); }));
    // Local sin red simulada: 100 ms.
    CHECK(copilot.buffer_info().mode == BufferMode::Local);
    CHECK(copilot.buffer_info().delay_s == doctest::Approx(0.100));
    CHECK(copilot.buffer_info().delay_steps == 24);

    rally::sim::SimWorld world;
    world.build(rally::tests::flat_world(rally::sim::Surface::Asphalt, false, 20.0f));
    world.seal();
    world.set_telemetry(true);
    rally::sim::SimInput input;
    const double t0 = wall_seconds();
    std::uint32_t done = 0;
    double prev = copilot.buffer_info().delay_s;
    double prev_t = t0;
    double worst_rate = 0.0;
    bool sim_set = false;
    bool fixed_set = false;
    BufferMode mode_after_sim = BufferMode::Local;
    double delay_after_sim = 0.0;
    while (wall_seconds() - t0 < 9.0) {
        const double now = wall_seconds();
        if (!sim_set) {
            copilot.set_impairment(Impairment{0.100, 0.020, 0.0}, 5);
            sim_set = true;
        }
        if (!fixed_set && now - t0 >= 5.0) {
            mode_after_sim = copilot.buffer_info().mode;
            delay_after_sim = copilot.buffer_info().delay_s;
            copilot.set_fixed_buffer(0.150);
            fixed_set = true;
        }
        const std::uint32_t due = static_cast<std::uint32_t>((now - t0) * 240.0);
        while (done < due) {
            world.step(input);
            ++done;
        }
        host.after_steps(world, done, false);
        host.service();
        copilot.service(now);
        const double d = copilot.buffer_info().delay_s;
        if (now > prev_t) {
            worst_rate = std::max(worst_rate, std::abs(d - prev) / (now - prev_t));
        }
        prev = d;
        prev_t = now;
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    std::printf("net_copilot_buffer: a los 5 s con red simulada +-20 ms: modo %d, buffer %.1f ms; "
                "con el valor fijo de 150 ms a los 9 s: %.1f ms; mayor cambio %.2f ms/s\n",
                static_cast<int>(mode_after_sim), delay_after_sim * 1000.0,
                copilot.buffer_info().delay_s * 1000.0, worst_rate * 1000.0);
    CHECK(mode_after_sim == BufferMode::Auto);
    CHECK(delay_after_sim < 0.100);
    CHECK(delay_after_sim >= 0.060);
    CHECK(copilot.buffer_info().mode == BufferMode::Fixed);
    CHECK(copilot.buffer_info().delay_s > delay_after_sim);
    CHECK(copilot.buffer_info().delay_s < 0.150); // 4 s a 5 ms/s: aún no ha llegado
    CHECK(worst_rate <= 0.0055);
}
