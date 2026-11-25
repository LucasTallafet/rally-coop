#include "io/recording.h"
#include "platform/stage_chunks.h"
#include "platform/stage_look.h"
#include "platform/stage_mesh.h"
#include "platform/stage_near_mesh.h"
#include "platform/stage_surface.h"
#include "sim/stage_axis.h"
#include "sim/stage_ground.h"
#include "sim/stage_roughness.h"
#include "sim/stage_track.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

// Malla cercana de la parte B (irregularidad-b-dibujo, lote 8), sin ventana: la altura dibujada de
// un bache es la de la función de la rueda, sin parte B no hay nada nuevo, no hay grietas ni
// solapes con el núcleo y la parte B se apaga donde acaba la zona.

using namespace rally::platform;
namespace sim = rally::sim;

namespace {

struct World {
    std::string text;
    sim::StageTrack track;
    sim::StageGround ground;
    std::unique_ptr<StageSurface> surface;
    StagePalette palette{};

    void load(const std::string& stage_text) {
        text = stage_text;
        const sim::StageParseResult parsed = sim::StageTrack::build(text, track);
        REQUIRE_MESSAGE(parsed.ok, parsed.error);
        ground = sim::StageGround::build(track);
        surface = std::make_unique<StageSurface>(ground);
        for (int s = 0; s < sim::kSurfaceCount; ++s) {
            palette[static_cast<std::size_t>(s)] = {static_cast<unsigned char>(60 + 30 * s),
                                                    static_cast<unsigned char>(70 + 20 * s),
                                                    static_cast<unsigned char>(80 + 10 * s)};
        }
    }
};

std::string read_stage(const char* name) {
    std::string text;
    std::string error;
    const std::string path = std::string(RALLY_SOURCE_DIR "/data/stages/") + name;
    REQUIRE_MESSAGE(rally::io::read_file(path, text, error), error);
    return text;
}

// Se construye una sola vez (el ctest de Debug es lento).
World& sierra() {
    static World* w = [] {
        auto* world = new World;
        world->load(read_stage("sierra.stage"));
        return world;
    }();
    return *w;
}

World& sierra_flat() {
    static World* w = [] {
        auto* world = new World;
        world->load(sim::stage_text_without_irregularity(read_stage("sierra.stage")));
        return world;
    }();
    return *w;
}

World& lazadas() {
    static World* w = [] {
        auto* world = new World;
        world->load(read_stage("lazadas.stage"));
        return world;
    }();
    return *w;
}

// Altura (mundo) de la malla cercana en (x, z): la de la cara que lo contiene, interpolada.
bool near_height(const World& w, const StageNearBuffers& buffers, double x, double z, double& y) {
    const std::vector<float>& p = buffers.mesh.positions;
    const double lx = x - w.ground.origin_x();
    const double lz = z - w.ground.origin_z();
    for (std::size_t f = 0; f + 8 < p.size() / 3 * 3 + 1 && f + 2 < p.size() / 3; f += 3) {
        const double ax = p[3 * f];
        const double ay = p[3 * f + 1];
        const double az = p[3 * f + 2];
        const double bx = p[3 * (f + 1)];
        const double by = p[3 * (f + 1) + 1];
        const double bz = p[3 * (f + 1) + 2];
        const double cx = p[3 * (f + 2)];
        const double cy = p[3 * (f + 2) + 1];
        const double cz = p[3 * (f + 2) + 2];
        const double det = (bz - cz) * (ax - cx) + (cx - bx) * (az - cz);
        if (std::abs(det) < 1e-12) {
            continue;
        }
        const double l1 = ((bz - cz) * (lx - cx) + (cx - bx) * (lz - cz)) / det;
        const double l2 = ((cz - az) * (lx - cx) + (ax - cx) * (lz - cz)) / det;
        const double l3 = 1.0 - l1 - l2;
        constexpr double kEdge = -1e-9;
        if (l1 >= kEdge && l2 >= kEdge && l3 >= kEdge) {
            y = w.ground.origin_y() + l1 * ay + l2 * by + l3 * cy;
            return true;
        }
    }
    return false;
}

std::uint32_t interval_of(const World& w, double s) {
    const std::vector<double>& sections = w.ground.sections();
    const auto it = std::upper_bound(sections.begin(), sections.end(), s);
    return static_cast<std::uint32_t>(std::max<std::ptrdiff_t>(it - sections.begin() - 1, 0));
}

} // namespace

TEST_CASE("stage near mesh: zone exists only with part B") {
    const StageZone zone = stage_zone(sierra().track, sierra().ground);
    CHECK(zone.active);
    CHECK(zone.ditch == sim::kStageDitchSegments);
    // 9 tramos de cuneta por lado: (0,25 + 0,05 de cuerda) / 3,75 cm = 8, más uno.
    CHECK(zone.first == sim::kStageDitchSegments + 1 - 9);
    CHECK(zone.last == sim::kStageDitchSegments + sim::kStageCoreVertices + 9);
    CHECK_FALSE(stage_zone(sierra_flat().track, sierra_flat().ground).active);
    CHECK_FALSE(stage_zone(lazadas().track, lazadas().ground).active);
}

TEST_CASE("stage near mesh: without part B there is no near mesh and the core is untouched") {
    for (World* w : {&sierra_flat(), &lazadas()}) {
        const StageNear near_mesh(w->track, w->ground, w->palette);
        CHECK_FALSE(near_mesh.zone().active);
        StageNearBuffers out;
        CHECK_FALSE(near_mesh.build_interval(3, out));
        CHECK(out.mesh.vertex_count() == 0);
        // El reparto deja todo como resto, en el mismo orden: el núcleo es el de hoy.
        const StageChunks chunks = StageChunks::build(w->ground);
        std::vector<std::uint32_t> rest;
        std::vector<std::uint32_t> in_zone;
        for (const StageChunk& chunk : chunks.core()) {
            const std::uint32_t* list = chunks.core_triangles().data() + chunk.first;
            split_zone_triangles(w->ground, near_mesh.zone(), list, chunk.count, rest, in_zone);
            CHECK(in_zone.empty());
            CHECK(rest == std::vector<std::uint32_t>(list, list + chunk.count));
        }
    }
}

TEST_CASE("stage near mesh: the zone and the rest cover the core once") {
    const World& w = sierra();
    const StageNear near_mesh(w.track, w.ground, w.palette);
    REQUIRE(near_mesh.zone().active);
    CHECK(near_mesh.missing_strips() == 0);
    const StageChunks chunks = StageChunks::build(w.ground);
    std::size_t total = 0;
    std::size_t zoned = 0;
    std::vector<std::uint32_t> rest;
    std::vector<std::uint32_t> in_zone;
    std::vector<char> seen(w.ground.triangles().size(), 0);
    for (const StageChunk& chunk : chunks.core()) {
        const std::uint32_t* list = chunks.core_triangles().data() + chunk.first;
        split_zone_triangles(w.ground, near_mesh.zone(), list, chunk.count, rest, in_zone);
        CHECK(rest.size() + in_zone.size() == chunk.count);
        for (const std::vector<std::uint32_t>* part : {&rest, &in_zone}) {
            for (const std::uint32_t t : *part) {
                CHECK(seen[t] == 0);
                seen[t] = 1;
            }
        }
        total += chunk.count;
        zoned += in_zone.size();
    }
    CHECK(total == w.ground.triangles().size());
    // Las tiras de la zona: 2 triángulos por tira y por intervalo.
    CHECK(zoned == 2 * static_cast<std::size_t>(near_mesh.zone().strips()) *
                       (w.ground.sections().size() - 1));
}

TEST_CASE("stage near mesh: the rough part is zero past the zone edge (premise P1)") {
    const World& w = sierra();
    const StageNear near_mesh(w.track, w.ground, w.palette);
    REQUIRE(near_mesh.zone().active);
    // Sobre los nodos reales: en cada intervalo, los vértices más lejanos del centro a cada lado
    // (los del borde de la zona) no suben nada, y ninguno que suba pasa de la franja.
    const std::size_t count = w.ground.sections().size() - 1;
    int checked = 0;
    int border = 0;
    for (int n = 0; n < 40; ++n) {
        const auto i = static_cast<std::uint32_t>((static_cast<double>(n) + 0.5) / 40.0 *
                                                  static_cast<double>(count));
        StageNearBuffers buffers;
        REQUIRE(near_mesh.build_interval(i, buffers));
        const std::vector<float>& p = buffers.mesh.positions;
        const double hint = w.ground.sections()[i];
        std::vector<double> ts(p.size() / 3);
        std::vector<double> centers(p.size() / 3);
        std::vector<double> outers(p.size() / 3);
        double t_min = 1e300;
        double t_max = -1e300;
        for (std::size_t v = 0; v < ts.size(); ++v) {
            const double x = w.ground.origin_x() + p[3 * v];
            const double z = w.ground.origin_z() + p[3 * v + 2];
            const sim::StageReliefFrame f = sim::stage_relief_frame(w.track, hint, x, z);
            ts[v] = f.t - f.center;
            centers[v] = f.center;
            outers[v] =
                ts[v] < 0.0 ? f.half_left + f.shoulder_left : f.half_right + f.shoulder_right;
            t_min = std::min(t_min, ts[v]);
            t_max = std::max(t_max, ts[v]);
        }
        for (std::size_t v = 0; v < ts.size(); ++v) {
            const bool edge = ts[v] <= t_min + 0.02 || ts[v] >= t_max - 0.02;
            if (edge) {
                CHECK(buffers.lift[v] == 0.0f);
                ++border;
            }
            // Todo lo que sube está dentro de la franja de la parte B.
            if (buffers.lift[v] != 0.0f) {
                CHECK(std::abs(ts[v]) < outers[v] + kNearZoneMargin + 1e-6);
            }
            ++checked;
        }
    }
    CHECK(checked > 1000);
    CHECK(border > 40);
}

TEST_CASE("stage near mesh: drawn height at the centre of every bump is the wheel function") {
    const World& w = sierra();
    const StageNear near_mesh(w.track, w.ground, w.palette);
    REQUIRE(near_mesh.zone().active);
    const std::vector<sim::StageBump>& bumps = w.track.roughness().bumps();
    REQUIRE(!bumps.empty());
    // Todos los baches si son pocos; si no, uno de cada k para que Debug no tarde.
    const std::size_t stride = std::max<std::size_t>(1, bumps.size() / 120);
    double worst = 0.0;
    int checked = 0;
    int failed = 0;
    int missing = 0;
    for (std::size_t n = 0; n < bumps.size(); n += stride) {
        const sim::StageBump& b = bumps[n];
        if (b.depth == 0.0) {
            continue;
        }
        // El centro exacto, por su cuenta: la normal del esqueleto en b.s y 3 vueltas de punto
        // fijo con el marco de la rueda hasta que su (s, t) sea el del bache.
        const sim::StagePose pose = w.track.pose(b.s);
        double x = pose.x + b.t * std::cos(pose.heading);
        double z = pose.z + b.t * std::sin(pose.heading);
        for (int it = 0; it < 3; ++it) {
            const sim::StageReliefFrame f = sim::stage_relief_frame(w.track, b.s, x, z);
            x += (b.s - f.s) * f.tx - (b.t - f.t) * f.tz;
            z += (b.s - f.s) * f.tz + (b.t - f.t) * f.tx;
        }
        StageNearBuffers buffers;
        const std::uint32_t i = interval_of(w, b.s);
        // Las tiras de las cuatro vecinas pueden faltar al borde del tramo.
        if (!near_mesh.build_interval(i, buffers)) {
            ++missing;
            continue;
        }
        double drawn = 0.0;
        if (!near_height(w, buffers, x, z, drawn)) {
            ++missing;
            continue;
        }
        double core_y = 0.0;
        sim::Surface surface{};
        REQUIRE(w.surface->core_at(x, z, core_y, surface));
        const sim::StageReliefFrame frame = sim::stage_relief_frame(w.track, b.s, x, z);
        const sim::StageRoughFrame rf = sim::stage_rough_frame(w.track, frame);
        const sim::StageRoughSample parts = sim::stage_rough_parts(w.track, rf, frame.s, frame.t);
        const double expected = core_y + parts.band + parts.ridge + parts.rut + parts.bump;
        const double error = std::abs(drawn - expected);
        worst = std::max(worst, error);
        failed += error > 1e-3 ? 1 : 0;
        ++checked;
    }
    std::printf("[near] baches comprobados %d de %zu, sin malla %d, peor error %.3f mm\n", checked,
                bumps.size(), missing, worst * 1000.0);
    CHECK(checked > 20);
    CHECK(missing == 0);
    CHECK(failed == 0);
    CHECK(worst <= 1e-3);
}

TEST_CASE("stage near mesh: faces tile the strip once, with no gaps or overlaps") {
    const World& w = sierra();
    const StageNear near_mesh(w.track, w.ground, w.palette);
    REQUIRE(near_mesh.zone().active);
    const std::vector<double>& sections = w.ground.sections();
    const std::size_t strips = static_cast<std::size_t>(near_mesh.zone().strips());
    int checked = 0;
    for (const double fraction : {0.02, 0.2, 0.37, 0.5, 0.71, 0.93}) {
        const auto i =
            static_cast<std::uint32_t>(fraction * static_cast<double>(sections.size() - 2));
        StageNearBuffers buffers;
        REQUIRE(near_mesh.build_interval(i, buffers));
        // Área en planta de las caras (todas hacia arriba: positiva) frente a la de los triángulos
        // del núcleo de esas tiras.
        double near_area = 0.0;
        const std::vector<float>& p = buffers.mesh.positions;
        for (std::size_t f = 0; f + 2 < p.size() / 3; f += 3) {
            const double ax = p[3 * f], az = p[3 * f + 2];
            const double bx = p[3 * (f + 1)], bz = p[3 * (f + 1) + 2];
            const double cx = p[3 * (f + 2)], cz = p[3 * (f + 2) + 2];
            const double area = 0.5 * ((bz - az) * (cx - ax) - (bx - ax) * (cz - az));
            CHECK(area >= 0.0);
            near_area += area;
        }
        double core_area = 0.0;
        std::size_t triangles = 0;
        for (const sim::StageTriangle& t : w.ground.triangles()) {
            if (t.section != i) {
                continue;
            }
            const auto col = [&](std::uint32_t v) {
                return static_cast<int>(v % w.ground.vertices_per_section());
            };
            const int lo = std::min({col(t.a), col(t.b), col(t.c)});
            const int hi = std::max({col(t.a), col(t.b), col(t.c)});
            if (lo < near_mesh.zone().first || hi > near_mesh.zone().last || hi - lo != 1) {
                continue;
            }
            const sim::StageVertex& a = w.ground.vertices()[t.a];
            const sim::StageVertex& b = w.ground.vertices()[t.b];
            const sim::StageVertex& c = w.ground.vertices()[t.c];
            core_area += std::abs(0.5 * ((b.z - a.z) * (c.x - a.x) - (b.x - a.x) * (c.z - a.z)));
            ++triangles;
        }
        CHECK(triangles == 2 * strips);
        CHECK(near_area == doctest::Approx(core_area).epsilon(1e-4));
        ++checked;
    }
    CHECK(checked == 6);
}

TEST_CASE("stage near mesh: without tint the faces are the core colour") {
    const World& w = sierra();
    const StageNear near_mesh(w.track, w.ground, w.palette);
    REQUIRE(near_mesh.zone().active);
    // Un intervalo de la grava, lejos de baches: las caras sin lift tienen el color del núcleo
    // sombreado por su propia normal.
    StageNearBuffers buffers;
    REQUIRE(near_mesh.build_interval(interval_of(w, 12.3), buffers));
    const std::vector<float>& p = buffers.mesh.positions;
    int flat = 0;
    int checked = 0;
    for (std::size_t f = 0; f + 2 < p.size() / 3; f += 3) {
        if (buffers.lift[f] != 0.0f || buffers.lift[f + 1] != 0.0f || buffers.lift[f + 2] != 0.0f) {
            continue;
        }
        ++flat;
        const float nx = (p[3 * (f + 1) + 1] - p[3 * f + 1]) * (p[3 * (f + 2) + 2] - p[3 * f + 2]) -
                         (p[3 * (f + 1) + 2] - p[3 * f + 2]) * (p[3 * (f + 2) + 1] - p[3 * f + 1]);
        const float ny = (p[3 * (f + 1) + 2] - p[3 * f + 2]) * (p[3 * (f + 2)] - p[3 * f]) -
                         (p[3 * (f + 1)] - p[3 * f]) * (p[3 * (f + 2) + 2] - p[3 * f + 2]);
        const float nz = (p[3 * (f + 1)] - p[3 * f]) * (p[3 * (f + 2) + 1] - p[3 * f + 1]) -
                         (p[3 * (f + 1) + 1] - p[3 * f + 1]) * (p[3 * (f + 2)] - p[3 * f]);
        const float shade = stage_shade(nx, ny, nz);
        // Las tres esquinas con el mismo color: lo que el plano sombreado da con el color de la
        // tira, que es uno de los de la paleta o de la roca y la cuneta.
        bool matches = false;
        for (int c = 0; c < sim::kStageCoreVertices + 4 && !matches; ++c) {
            const StageLookStyle style;
            std::array<unsigned char, 3> rgb{};
            if (c < sim::kSurfaceCount) {
                rgb = w.palette[static_cast<std::size_t>(c)];
            } else {
                rgb = stage_core_rgb(w.palette, style, sim::Surface::Dirt, sim::StageLook::Ditch);
            }
            const auto want = [&](int k) {
                return static_cast<unsigned char>(
                    static_cast<float>(rgb[static_cast<std::size_t>(k)]) * shade);
            };
            matches = buffers.mesh.colors[4 * f] == want(0) &&
                      buffers.mesh.colors[4 * f + 1] == want(1) &&
                      buffers.mesh.colors[4 * f + 2] == want(2);
        }
        CHECK(matches);
        ++checked;
    }
    CHECK(flat > 0);
    CHECK(checked == flat);
}

TEST_CASE("stage near cache: fills around the eye, stays quiet, follows a jump") {
    const World& w = sierra();
    const StageNear near_mesh(w.track, w.ground, w.palette);
    REQUIRE(near_mesh.zone().active);
    const StageChunks chunks = StageChunks::build(w.ground);
    std::vector<std::vector<std::uint32_t>> lists;
    std::vector<std::uint32_t> rest;
    for (const StageChunk& chunk : chunks.core()) {
        lists.emplace_back();
        split_zone_triangles(w.ground, near_mesh.zone(),
                             chunks.core_triangles().data() + chunk.first, chunk.count, rest,
                             lists.back());
    }
    StageNearCache cache;
    cache.reset(&near_mesh, &chunks, lists);
    const auto eye_at = [&](double s, double& x, double& z) {
        const sim::StagePose pose = w.track.pose(s);
        x = pose.x;
        z = pose.z;
    };
    const auto near_distance = [&](std::size_t i, double x, double z) {
        return StageChunks::distance(chunks.core()[i], x, z);
    };
    double x = 0.0;
    double z = 0.0;
    eye_at(300.0, x, z);
    StageNearCache::Update update;
    cache.build_all(x, z, update);
    CHECK(!update.completed.empty());
    for (const int i : update.completed) {
        CHECK(near_distance(static_cast<std::size_t>(i), x, z) <= kNearBuildDistance);
        CHECK(cache.buffers(i).mesh.vertex_count() > 0);
        CHECK(cache.buffers(i).lift.size() == cache.buffers(i).mesh.vertex_count());
    }
    // Todo lo que queda a menos de kNearRadius del ojo está listo: no hay hueco.
    for (std::size_t i = 0; i < cache.size(); ++i) {
        if (cache.has(static_cast<int>(i)) && near_distance(i, x, z) <= kNearRadius) {
            CHECK(cache.ready(static_cast<int>(i)));
        }
    }
    // Con el ojo quieto no se construye nada más ni se suelta nada.
    const std::int64_t built = cache.intervals_built();
    update.clear();
    cache.begin(x, z, update);
    CHECK_FALSE(cache.step(update));
    CHECK(cache.intervals_built() == built);
    CHECK(update.released.empty());
    CHECK(update.completed.empty());
    // Un salto lejos (recolocar): lo viejo se suelta, lo nuevo se construye.
    double x2 = 0.0;
    double z2 = 0.0;
    eye_at(2600.0, x2, z2);
    update.clear();
    cache.begin(x2, z2, update);
    CHECK(!update.released.empty());
    while (cache.step(update)) {
    }
    for (std::size_t i = 0; i < cache.size(); ++i) {
        if (cache.ready(static_cast<int>(i))) {
            CHECK(near_distance(i, x2, z2) <= kNearKeepDistance);
        }
        if (cache.has(static_cast<int>(i)) && near_distance(i, x2, z2) <= kNearRadius) {
            CHECK(cache.ready(static_cast<int>(i)));
        }
    }
}

TEST_CASE("stage near lines: only with part B, with the same lift as the mesh") {
    const World& w = sierra();
    const sim::TestZone noise;
    StageNearBuffers lines;
    build_near_lines(w.track, *w.surface, noise, lines);
    CHECK(lines.mesh.vertex_count() > 0);
    CHECK(lines.lift.size() == lines.mesh.vertex_count());
    StageNearBuffers none;
    build_near_lines(sierra_flat().track, *sierra_flat().surface, noise, none);
    CHECK(none.mesh.vertex_count() == 0);
    StageMeshBuffers ruts;
    build_rut_strips(w.track, *w.surface, w.palette, StageLookStyle{}, ruts);
    CHECK(ruts.vertex_count() > 0);
    CHECK(ruts.vertex_count() % 3 == 0);
    build_rut_strips(sierra_flat().track, *sierra_flat().surface, sierra_flat().palette,
                     StageLookStyle{}, ruts);
    CHECK(ruts.vertex_count() == 0);
}
