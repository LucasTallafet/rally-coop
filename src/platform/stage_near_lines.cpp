#include "platform/stage_near_mesh.h"
#include "sim/stage_roughness.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace rally::platform {

// Las líneas de la capa y las tiras de color de las roderas lejanas (irregularidad-b-dibujo). Lo
// que buscé antes de escribirlas: build_stage_lines (stage_mesh.cpp) da las líneas de siempre, sin
// la subida de la parte B ni filas en s; no se puede ampliar sin cambiar sus búferes cuando no hay
// parte B (criterio 2), así que van aparte.

void build_near_lines(const sim::StageTrack& track, const StageSurface& surface,
                      const sim::TestZone& noise, StageNearBuffers& out) {
    out.clear();
    if (!track.roughness().active()) {
        return;
    }
    const sim::StageGround& g = surface.ground();
    constexpr unsigned char kWhite[3] = {224, 224, 217};
    constexpr int kRows = static_cast<int>(kStageLineWidth / kNearLineStep + 0.5);
    struct Vertex {
        float x, y, z, lift;
    };
    for (const double s : stage_line_positions(track.axis().length())) {
        const sim::StagePose pose = track.pose(s);
        const double sh = std::sin(pose.heading);
        const double ch = std::cos(pose.heading);
        const sim::StageRoadEdges edges = track.road(s).edges;
        const double left = edges.center - edges.half_left;
        const double width = edges.half_left + edges.half_right;
        const int cols = std::max(1, static_cast<int>(std::ceil(width / kNearLineStep)));
        std::vector<Vertex> grid(static_cast<std::size_t>((kRows + 1) * (cols + 1)));
        for (int r = 0; r <= kRows; ++r) {
            const double a = -0.5 * kStageLineWidth + kStageLineWidth * r / kRows;
            for (int c = 0; c <= cols; ++c) {
                const double t = left + width * c / cols;
                const double x = pose.x + t * ch + a * sh;
                const double z = pose.z + t * sh - a * ch;
                const StageHit hit = surface.query(x, z);
                const double base = hit.valid ? hit.y : pose.y;
                const sim::StageReliefFrame f = sim::stage_relief_frame(track, s + a, x, z);
                const double h = sim::stage_relief_height(f, noise, f.s, f.t, x, z);
                const sim::StageRoughFrame rf = sim::stage_rough_frame(track, f);
                const sim::StageRoughSample parts = sim::stage_rough_parts(track, rf, f.s, f.t);
                const double lift = parts.band + parts.ridge + parts.rut + parts.bump;
                grid[static_cast<std::size_t>(r * (cols + 1) + c)] = {
                    static_cast<float>(x - g.origin_x()),
                    static_cast<float>(base + h + lift + kStageLineLift - g.origin_y()),
                    static_cast<float>(z - g.origin_z()), static_cast<float>(lift)};
            }
        }
        const auto at = [&](int r, int c) -> const Vertex& {
            return grid[static_cast<std::size_t>(r * (cols + 1) + c)];
        };
        const auto emit = [&](const Vertex& p, const Vertex& q, const Vertex& r) {
            const float ny = (q.z - p.z) * (r.x - p.x) - (q.x - p.x) * (r.z - p.z);
            const Vertex* v[3] = {&p, ny >= 0.0f ? &q : &r, ny >= 0.0f ? &r : &q};
            for (const Vertex* w : v) {
                out.mesh.positions.insert(out.mesh.positions.end(), {w->x, w->y, w->z});
                out.mesh.colors.insert(out.mesh.colors.end(), {kWhite[0], kWhite[1], kWhite[2],
                                                               static_cast<unsigned char>(255)});
                out.lift.push_back(w->lift);
            }
        };
        for (int r = 0; r < kRows; ++r) {
            for (int c = 0; c < cols; ++c) {
                emit(at(r, c), at(r, c + 1), at(r + 1, c + 1));
                emit(at(r, c), at(r + 1, c + 1), at(r + 1, c));
            }
        }
    }
}

void build_rut_strips(const sim::StageTrack& track, const StageSurface& surface,
                      const StagePalette& palette, const StageLookStyle& style,
                      StageMeshBuffers& out) {
    out.positions.clear();
    out.colors.clear();
    out.indices.clear();
    out.indexed = false;
    const sim::StageRoughness& rough = track.roughness();
    if (!rough.active()) {
        return;
    }
    const sim::StageGround& g = surface.ground();
    const double length = track.axis().length();
    const int count = static_cast<int>(std::ceil(length / kNearRutStep));
    struct Vertex {
        float x, y, z;
    };
    for (const int side : {-1, 1}) {
        // Dos filas de vértices (borde izquierdo y derecho de la rodada) por muestra de s.
        std::vector<Vertex> rows[2];
        std::vector<double> depth;
        std::vector<std::array<unsigned char, 3>> color;
        for (int n = 0; n <= count; ++n) {
            const double s = std::min(length, n * kNearRutStep);
            const sim::StagePose pose = track.pose(s);
            const sim::StageRoadEdges edges = track.road(s).edges;
            const double nx = std::cos(pose.heading);
            const double nz = std::sin(pose.heading);
            const double d = rough.rut_depth(s);
            depth.push_back(d);
            const double centre = edges.center + side * sim::kStageRutOffset;
            for (int e = 0; e < 2; ++e) {
                const double t = centre + (e == 0 ? -1.0 : 1.0) * sim::kStageRutHalfWidth;
                const double x = pose.x + t * nx;
                const double z = pose.z + t * nz;
                const StageHit hit = surface.query(x, z);
                rows[e].push_back({static_cast<float>(x - g.origin_x()),
                                   static_cast<float>((hit.valid ? hit.y : pose.y) +
                                                      kStageLineLift - g.origin_y()),
                                   static_cast<float>(z - g.origin_z())});
            }
            // Color de la calzada con el sombreado de su normal (diferencias a ±0,5 m).
            const double cx = pose.x + centre * nx;
            const double cz = pose.z + centre * nz;
            const auto height = [&](double x, double z) {
                const StageHit hit = surface.query(x, z);
                return hit.valid ? hit.y : pose.y;
            };
            const float shade =
                stage_shade(static_cast<float>(height(cx - 0.5, cz) - height(cx + 0.5, cz)), 1.0f,
                            static_cast<float>(height(cx, cz - 0.5) - height(cx, cz + 0.5)));
            const std::array<unsigned char, 3> rgb =
                stage_core_rgb(palette, style, pose.surface, sim::StageLook::Road);
            const double k = std::clamp(d / kNearRutFull, 0.0, 1.0);
            std::array<unsigned char, 3> c{};
            for (std::size_t i = 0; i < 3; ++i) {
                c[i] = static_cast<unsigned char>(static_cast<float>(rgb[i]) *
                                                  static_cast<float>(1.0 - kNearRutDarken[i] * k) *
                                                  shade);
            }
            color.push_back(c);
        }
        for (int n = 0; n < count; ++n) {
            const auto k = static_cast<std::size_t>(n);
            if (depth[k] == 0.0 && depth[k + 1] == 0.0) {
                continue; // sin rodada: nada que dibujar
            }
            const auto emit = [&](const Vertex& p, const Vertex& q, const Vertex& r,
                                  const std::array<unsigned char, 3>& c) {
                const float ny = (q.z - p.z) * (r.x - p.x) - (q.x - p.x) * (r.z - p.z);
                const Vertex* v[3] = {&p, ny >= 0.0f ? &q : &r, ny >= 0.0f ? &r : &q};
                for (const Vertex* w : v) {
                    out.positions.insert(out.positions.end(), {w->x, w->y, w->z});
                    out.colors.insert(out.colors.end(),
                                      {c[0], c[1], c[2], static_cast<unsigned char>(255)});
                }
            };
            emit(rows[0][k], rows[1][k], rows[1][k + 1], color[k]);
            emit(rows[0][k], rows[1][k + 1], rows[0][k + 1], color[k + 1]);
        }
    }
}

} // namespace rally::platform
