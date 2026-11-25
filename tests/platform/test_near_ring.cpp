#include "new_counter.h"
#include "platform/near_ring.h"
#include "sim/test_zone.h"

#include <doctest/doctest.h>

#include <cstdint>

// El anillo de la rejilla cercana (NearRing, la que dibuja ZoneDraw), sin ventana: cada celda del
// anillo vale lo mismo que la muestra directa sobre sim::TestZone, tras el primer llenado, tras
// movimientos pequeños en los cuatro sentidos y en diagonal, con coordenadas negativas y tras
// saltos. Un anillo pequeño (radio 2 m, paso 0,25 m: 17 x 17 celdas) mide lo mismo que el de 30 m
// y es mucho más rápido en Debug.

using namespace rally::platform;
namespace sim = rally::sim;

namespace {

constexpr double kRadius = 2.0;
constexpr double kSpacing = 0.25;

NearTexel direct(const sim::TestZone& zone, double x, double z) {
    const sim::TestZone::MicroSample micro = zone.micro_sample(x, z);
    NearTexel texel;
    texel.height = static_cast<float>(zone.ground_height(x, z));
    texel.micro = static_cast<float>(micro.micro);
    texel.surface = static_cast<float>(micro.surface);
    return texel;
}

// Cuántas celdas de la ventana del anclaje difieren de la muestra directa (en los cuatro campos).
int mismatches(const NearRing& ring, const sim::TestZone& zone) {
    int bad = 0;
    for (int j = 0; j < ring.cells(); ++j) {
        for (int i = 0; i < ring.cells(); ++i) {
            const std::int64_t gx = ring.anchor_x() + i;
            const std::int64_t gz = ring.anchor_z() + j;
            const NearTexel got = ring.texel(gx, gz);
            const NearTexel want = direct(zone, static_cast<double>(gx) * kSpacing,
                                          static_cast<double>(gz) * kSpacing);
            if (got.height != want.height || got.micro != want.micro ||
                got.surface != want.surface || got.valid != want.valid) {
                ++bad;
            }
        }
    }
    return bad;
}

// Mueve el ojo y devuelve las celdas calculadas.
int move(NearRing& ring, const sim::TestZone& zone, double x, double z) {
    const auto sample = [&zone](double sx, double sz) { return direct(zone, sx, sz); };
    return ring.update(Vec3d{x, 0.0, z}, sample);
}

bool has_full(const NearRing& ring) {
    for (const NearRing::Upload& u : ring.pending()) {
        if (u.kind == NearRing::Upload::Kind::Full) {
            return true;
        }
    }
    return false;
}

} // namespace

TEST_CASE("near_ring: every cell is the direct sample after the first fill") {
    const sim::TestZone zone{};
    NearRing ring(kRadius, kSpacing);
    CHECK(ring.cells() == 17);
    CHECK(move(ring, zone, 10.1, 20.3) == ring.cells() * ring.cells());
    CHECK(has_full(ring));
    CHECK(mismatches(ring, zone) == 0);
    // Sin moverse de celda no calcula nada.
    CHECK(move(ring, zone, 10.11, 20.31) == 0);
    CHECK(ring.pending().empty());
}

TEST_CASE("near_ring: every cell is the direct sample after small moves in the four directions "
          "and diagonally") {
    const sim::TestZone zone{};
    NearRing ring(kRadius, kSpacing);
    double x = 10.1;
    double z = 20.3;
    move(ring, zone, x, z);
    const double steps[8][2] = {{0.25, 0.0},  {-0.5, 0.0},   {0.0, 0.75},  {0.0, -1.0},
                                {0.25, 0.25}, {-0.75, -0.5}, {1.0, -0.25}, {-0.25, 1.5}};
    for (const auto& step : steps) {
        x += step[0];
        z += step[1];
        const int computed = move(ring, zone, x, z);
        CHECK(computed > 0);
        CHECK_FALSE(has_full(ring));
        CHECK(mismatches(ring, zone) == 0);
    }
}

TEST_CASE("near_ring: negative coordinates use the ring slot of a negative index") {
    const sim::TestZone zone{};
    NearRing ring(kRadius, kSpacing);
    CHECK(ring.slot(-1) == ring.cells() - 1);
    CHECK(ring.slot(-ring.cells()) == 0);
    double x = -3.3;
    double z = -7.9;
    move(ring, zone, x, z);
    CHECK(ring.anchor_x() < 0);
    CHECK(ring.anchor_z() < 0);
    CHECK(mismatches(ring, zone) == 0);
    for (int n = 0; n < 6; ++n) {
        x += 0.5;
        z -= 0.25;
        move(ring, zone, x, z);
        CHECK(mismatches(ring, zone) == 0);
    }
    // Cruza el cero.
    for (int n = 0; n < 30; ++n) {
        x += 0.25;
        z += 0.5;
        move(ring, zone, x, z);
        CHECK(mismatches(ring, zone) == 0);
    }
    CHECK(ring.anchor_x() > -ring.cells());
}

TEST_CASE("near_ring: a jump of cells() minus one goes by rows and columns, a jump of cells() "
          "recalculates the whole ring") {
    const sim::TestZone zone{};
    NearRing ring(kRadius, kSpacing);
    const int n = ring.cells();
    double x = 5.0;
    double z = 5.0;
    move(ring, zone, x, z);
    x += (n - 1) * kSpacing;
    move(ring, zone, x, z);
    CHECK_FALSE(has_full(ring));
    CHECK(mismatches(ring, zone) == 0);
    z += (n - 1) * kSpacing;
    move(ring, zone, x, z);
    CHECK_FALSE(has_full(ring));
    CHECK(mismatches(ring, zone) == 0);
    x -= n * kSpacing;
    CHECK(move(ring, zone, x, z) == n * n);
    CHECK(has_full(ring));
    CHECK(mismatches(ring, zone) == 0);
    z += 5 * n * kSpacing;
    x += 2 * n * kSpacing;
    CHECK(move(ring, zone, x, z) == n * n);
    CHECK(has_full(ring));
    CHECK(mismatches(ring, zone) == 0);
    // invalidate(): la próxima actualización lo calcula todo.
    ring.invalidate();
    CHECK(move(ring, zone, x, z) == n * n);
    CHECK(mismatches(ring, zone) == 0);
}

TEST_CASE("near_ring: moving the ring does not allocate") {
    const sim::TestZone zone{};
    NearRing ring(kRadius, kSpacing);
    const auto sample = [&zone](double sx, double sz) { return direct(zone, sx, sz); };
    const std::uint64_t before = rally::tests::global_new_count();
    ring.update(Vec3d{3.0, 0.0, -4.0}, sample); // primer llenado
    int cells = 0;
    for (int n = 1; n <= 200; ++n) {
        cells += ring.update(Vec3d{3.0 + 0.37 * n, 0.0, -4.0 + 0.11 * n}, sample);
    }
    const std::uint64_t after = rally::tests::global_new_count();
    CHECK(after == before);
    CHECK(cells > 0);
}
