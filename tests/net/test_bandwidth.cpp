// Ancho de banda del estado del coche por ENet de verdad, por 127.0.0.1 (lote 10, red-casas,
// criterio 5): los contadores de ENet (totalSentData y totalSentPackets) más 28 B de IPv4/UDP por
// datagrama, en cada sentido, durante 10 s a 30 Hz con el escenario típico de notas (21 órdenes y
// el estado de las notas que el host publica tras cada una). El pico con la cola llena queda
// fuera (pendiente del consultor desde corregir-notas).

#include "car_worlds.h"
#include "game/notes.h"
#include "net/copilot.h"
#include "net/host.h"
#include "pump.h"
#include "sim/jolt_runtime.h"
#include "sim/sim_world.h"

#include <doctest/doctest.h>

#include <chrono>
#include <cstdint>
#include <cstdio>
#include <string>
#include <thread>

TEST_CASE("net_bandwidth: criterion 5, under 5 KB/s per direction at 30 Hz with 21 notes") {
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
    std::optional<WorldInfo> info;
    REQUIRE(pump(&host, {&copilot}, [&] {
        info = copilot.take_world();
        return info.has_value();
    }));

    rally::sim::SimWorld world;
    world.build(rally::tests::flat_world(rally::sim::Surface::Asphalt, false, 20.0f));
    world.seal();
    world.set_telemetry(true);
    rally::sim::SimInput input;
    input.throttle = rally::sim::kAxisMax / 2;
    rally::game::NoteQueue queue;
    queue.reset(5000.0);

    const LinkStats h0 = host.stats();
    const LinkStats c0 = copilot.stats();
    const double t0 = wall_seconds();
    std::uint32_t done = 0;
    int orders = 0;
    double next_order = t0;
    while (wall_seconds() - t0 < 10.0) {
        const double now = wall_seconds();
        const std::uint32_t due = static_cast<std::uint32_t>((now - t0) * 240.0);
        while (done < due) {
            world.step(input);
            ++done;
        }
        host.after_steps(world, done, false);
        host.service();
        rally::game::NoteOrder o;
        while (host.take_note_order(o)) {
            queue.apply(o, 0.0);
        }
        host.publish_notes(queue);
        copilot.service(now);
        if (orders < 21 && now >= next_order) {
            if (copilot.send_note_order(rally::game::corner_order(100.0 * (orders + 1),
                                                                  rally::game::NoteGrade::G3,
                                                                  rally::game::NoteSide::Left))) {
                ++orders;
            }
            next_order = now + 10.0 / 21.0;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    const double elapsed = wall_seconds() - t0;
    const LinkStats h1 = host.stats();
    const LinkStats c1 = copilot.stats();
    auto kbps = [&](const LinkStats& a, const LinkStats& b) {
        const double bytes = static_cast<double>(b.bytes_out - a.bytes_out) +
                             28.0 * static_cast<double>(b.datagrams_out - a.datagrams_out);
        return bytes / elapsed;
    };
    const double host_out = kbps(h0, h1);
    const double copilot_out = kbps(c0, c1);
    const double host_dgrams = static_cast<double>(h1.datagrams_out - h0.datagrams_out) / elapsed;
    // Por Tailscale (WireGuard): unos 60 B más por datagrama; cifra calculada, no criterio.
    const double host_tailscale = host_out + 60.0 * host_dgrams;
    std::printf("net_bandwidth: %.1f s, %d ordenes de notas; host -> copiloto %.2f KB/s "
                "(%.1f datagramas/s), copiloto -> host %.2f KB/s, con IPv4/UDP; por Tailscale "
                "(+60 B por datagrama) el host mandaria %.2f KB/s (calculado)\n",
                elapsed, orders, host_out / 1000.0, host_dgrams, copilot_out / 1000.0,
                host_tailscale / 1000.0);
    CHECK(orders == 21);
    CHECK(host_out < 5000.0);
    CHECK(copilot_out < 5000.0);
    CHECK(host_out > 1000.0); // 30 estados por segundo: si no, no se mandó lo que se dice
}
