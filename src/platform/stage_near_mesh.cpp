#include "platform/stage_near_mesh.h"

#include "platform/stage_chunks.h"
#include "sim/stage_roughness.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace rally::platform {

namespace {

using Vec3 = std::array<double, 3>;

// Un nodo de la malla cercana: posición (float relativa al origen del suelo, con la altura
// entera), lo que sube la parte B y el tinte de las partes.
struct Node {
    double p = 0.0; // tira + fracción a lo ancho de la tira (para mezclar dos líneas)
    float x = 0.0f, y = 0.0f, z = 0.0f;
    float lift = 0.0f;
    float mul[3] = {1.0f, 1.0f, 1.0f};
    float light = 0.0f;
};

struct Line {
    double u = 0.0;
    std::vector<Node> nodes;
};

// Un bache con su nodo: (u, v) dentro de la tira `strip` del intervalo.
struct BumpNode {
    int strip = 0;
    double u = 0.0;
    double v = 0.0;
    const sim::StageBump* bump = nullptr;
};

// La columna `col` de la cuneta o del núcleo, en t: desde la calzada real de la sección.
std::vector<double> column_ts(const sim::StageTrack& track, const StageZone& zone, double s) {
    const sim::StageRoadEdges e = track.road(s).edges;
    const double road_left = e.center - e.half_left;
    const double road_right = e.center + e.half_right;
    const double core[sim::kStageCoreVertices] = {road_left - e.shoulder_left, road_left, e.center,
                                                  road_right, road_right + e.shoulder_right};
    const int n = zone.ditch;
    std::vector<double> ts(static_cast<std::size_t>(zone.last - zone.first + 1));
    for (int col = zone.first; col <= zone.last; ++col) {
        double t = 0.0;
        if (col <= n) {
            t = core[0] - sim::kStageDitchWidth * (n + 1 - col) / n;
        } else if (col <= n + sim::kStageCoreVertices) {
            t = core[col - (n + 1)];
        } else {
            t = core[4] + sim::kStageDitchWidth * (col - (n + 5)) / n;
        }
        ts[static_cast<std::size_t>(col - zone.first)] = t;
    }
    return ts;
}

// Estado de un intervalo: las esquinas de cada tira y las t de cada columna en sus dos secciones.
struct IntervalBuilder {
    const sim::StageTrack& track;
    const sim::StageGround& ground;
    const StageZone& zone;
    std::uint32_t index = 0;
    double s0 = 0.0;
    double ds = 0.0;
    std::vector<double> ts0, ts1;
    // Por tira: A (sección i, columna j), B (i, j + 1), C (i + 1, j), D (i + 1, j + 1), relativas
    // al origen del suelo.
    std::vector<std::array<Vec3, 4>> corners;
    int center_strip = 0; // tira que empieza en la columna central

    IntervalBuilder(const sim::StageTrack& t, const sim::StageGround& g, const StageZone& z,
                    std::uint32_t i)
        : track(t), ground(g), zone(z), index(i) {
        const std::vector<double>& sections = ground.sections();
        s0 = sections[i];
        ds = sections[i + 1] - sections[i];
        ts0 = column_ts(track, zone, s0);
        ts1 = column_ts(track, zone, s0 + ds);
        const auto vertex = [&](std::size_t section, int col) {
            const sim::StageVertex& v =
                ground.vertices()[section * zone.per + static_cast<std::size_t>(col)];
            return Vec3{static_cast<double>(v.x), static_cast<double>(v.y),
                        static_cast<double>(v.z)};
        };
        corners.resize(static_cast<std::size_t>(zone.strips()));
        for (int j = 0; j < zone.strips(); ++j) {
            const int col = zone.first + j;
            corners[static_cast<std::size_t>(j)] = {vertex(i, col), vertex(i, col + 1),
                                                    vertex(i + 1u, col), vertex(i + 1u, col + 1)};
        }
        center_strip = zone.ditch + 3 - zone.first;
    }

    // t de la columna j en la fracción u del intervalo.
    double column_t(int j, double u) const {
        const auto k = static_cast<std::size_t>(j);
        return ts0[k] + u * (ts1[k] - ts0[k]);
    }
    double t_at(int j, double u, double v) const {
        const double a = column_t(j, u);
        const double b = column_t(j + 1, u);
        return a + v * (b - a);
    }
    // El punto (u, v) de la tira j, en el triángulo del núcleo que lo contiene.
    Vec3 position(int j, double u, double v) const {
        const std::array<Vec3, 4>& c = corners[static_cast<std::size_t>(j)];
        Vec3 out{};
        for (int k = 0; k < 3; ++k) {
            if (u + v <= 1.0) {
                out[static_cast<std::size_t>(k)] =
                    c[0][static_cast<std::size_t>(k)] +
                    v * (c[1][static_cast<std::size_t>(k)] - c[0][static_cast<std::size_t>(k)]) +
                    u * (c[2][static_cast<std::size_t>(k)] - c[0][static_cast<std::size_t>(k)]);
            } else {
                out[static_cast<std::size_t>(k)] =
                    c[3][static_cast<std::size_t>(k)] +
                    (1.0 - v) *
                        (c[2][static_cast<std::size_t>(k)] - c[3][static_cast<std::size_t>(k)]) +
                    (1.0 - u) *
                        (c[1][static_cast<std::size_t>(k)] - c[3][static_cast<std::size_t>(k)]);
            }
        }
        return out;
    }
    // Posición en el mundo de (u, v) de la tira j.
    void world(int j, double u, double v, double& x, double& z) const {
        const Vec3 p = position(j, u, v);
        x = ground.origin_x() + p[0];
        z = ground.origin_z() + p[2];
    }
    // Marco de la parte B de la línea u: desde el punto central de la calzada.
    sim::StageRoughFrame rough_frame(double u) const {
        double x = 0.0;
        double z = 0.0;
        world(center_strip, u, 0.0, x, z);
        const sim::StageReliefFrame frame = sim::stage_relief_frame(track, s0 + u * ds, x, z);
        sim::StageRoughFrame rf = sim::stage_rough_frame(track, frame);
        rf.washboard = {0.0, 0.0}; // la tabla de lavar no se dibuja (λ 0,4 m)
        return rf;
    }

    Node make_node(int j, double u, double v, double s, double t,
                   const sim::StageRoughFrame& rf) const {
        Node node;
        node.p = static_cast<double>(j) + v;
        const Vec3 p = position(j, u, v);
        const sim::StageRoughSample parts = sim::stage_rough_parts(track, rf, s, t);
        const double lift = parts.band + parts.ridge + parts.rut + parts.bump;
        node.x = static_cast<float>(p[0]);
        node.y = static_cast<float>(p[1] + lift);
        node.z = static_cast<float>(p[2]);
        node.lift = static_cast<float>(lift);
        const double hole = std::clamp(-parts.bump / kNearHoleFull, 0.0, 1.0);
        const double mound = std::clamp(parts.bump / kNearMoundFull, 0.0, 1.0);
        const double rut = std::clamp(-parts.rut / kNearRutFull, 0.0, 1.0);
        const double ridge = std::clamp(parts.ridge / kNearRidgeFull, 0.0, 1.0);
        for (int k = 0; k < 3; ++k) {
            node.mul[k] = static_cast<float>((1.0 - kNearRutDarken[k] * rut) *
                                             (1.0 - kNearHoleDarken * hole));
        }
        node.light =
            static_cast<float>(std::max(kNearMoundLighten * mound, kNearRidgeLighten * ridge));
        return node;
    }

    // Los nodos de la línea u: los uniformes de cada tira (siempre las columnas) y los de los
    // baches de esa línea.
    Line line(double u, const std::vector<BumpNode>& bumps) const {
        Line out;
        out.u = u;
        const sim::StageRoughFrame rf = rough_frame(u);
        const double s = s0 + u * ds;
        for (int j = 0; j < zone.strips(); ++j) {
            const double width = std::abs(column_t(j + 1, u) - column_t(j, u));
            const int steps = std::max(1, static_cast<int>(std::ceil(width / kNearStepT - 1e-9)));
            for (int m = j == 0 ? 0 : 1; m <= steps; ++m) {
                const double v = static_cast<double>(m) / steps;
                const double t = t_at(j, u, v);
                bool near_bump = false;
                for (const BumpNode& b : bumps) {
                    if (b.strip == j && std::abs(v - b.v) * width < kNearMergeDistance) {
                        near_bump = true;
                    }
                }
                if (!near_bump) {
                    out.nodes.push_back(make_node(j, u, v, s, t, rf));
                }
            }
        }
        for (const BumpNode& b : bumps) {
            out.nodes.push_back(make_node(b.strip, u, b.v, b.bump->s, b.bump->t, rf));
        }
        std::sort(out.nodes.begin(), out.nodes.end(),
                  [](const Node& a, const Node& b) { return a.p < b.p; });
        return out;
    }

    // Dónde cae el centro de un bache: su tira y (u, v), afinado para que el (s, t) de ese punto
    // sea el del bache.
    bool locate(const sim::StageBump& b, BumpNode& out) const {
        double u = std::clamp((b.s - s0) / ds, 1e-3, 1.0 - 1e-3);
        int strip = -1;
        double v = 0.0;
        for (int j = 0; j < zone.strips(); ++j) {
            const double t0 = column_t(j, u);
            const double t1 = column_t(j + 1, u);
            if (b.t >= std::min(t0, t1) && b.t < std::max(t0, t1)) {
                strip = j;
                v = (b.t - t0) / (t1 - t0);
                break;
            }
        }
        if (strip < 0) {
            return false;
        }
        for (int it = 0; it < 2; ++it) {
            double x = 0.0;
            double z = 0.0;
            world(strip, u, v, x, z);
            const sim::StageReliefFrame f = sim::stage_relief_frame(track, s0 + u * ds, x, z);
            u = std::clamp(u + (b.s - f.s) / ds, 1e-3, 1.0 - 1e-3);
            const double width = column_t(strip + 1, u) - column_t(strip, u);
            v = std::clamp(v + (b.t - f.t) / width, 0.0, 1.0);
        }
        out = BumpNode{strip, u, v, &b};
        return true;
    }
};

void emit_face(const Node& a, const Node& b, const Node& c, const StageZone& zone,
               const std::vector<std::array<unsigned char, 3>>& strip_rgb, StageNearBuffers& out) {
    const Node* v[3] = {&a, &b, &c};
    float nx = (b.y - a.y) * (c.z - a.z) - (b.z - a.z) * (c.y - a.y);
    float ny = (b.z - a.z) * (c.x - a.x) - (b.x - a.x) * (c.z - a.z);
    float nz = (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
    if (nx * nx + ny * ny + nz * nz < 1e-18f) {
        return;
    }
    if (ny < 0.0f) {
        std::swap(v[1], v[2]);
        nx = -nx;
        ny = -ny;
        nz = -nz;
    }
    const float shade = stage_shade(nx, ny, nz);
    const double pmax = std::max({a.p, b.p, c.p});
    const int strip = std::clamp(static_cast<int>(std::floor(pmax - 1e-6)), 0, zone.strips() - 1);
    const std::array<unsigned char, 3>& rgb = strip_rgb[static_cast<std::size_t>(strip)];
    float mul[3] = {0.0f, 0.0f, 0.0f};
    float light = 0.0f;
    for (const Node* n : v) {
        for (int k = 0; k < 3; ++k) {
            mul[k] += n->mul[k] / 3.0f;
        }
        light += n->light / 3.0f;
    }
    unsigned char color[3];
    for (int k = 0; k < 3; ++k) {
        float ch = static_cast<float>(rgb[static_cast<std::size_t>(k)]) * mul[k];
        ch += (255.0f - ch) * light;
        color[k] = static_cast<unsigned char>(ch * shade);
    }
    for (const Node* n : v) {
        out.mesh.positions.push_back(n->x);
        out.mesh.positions.push_back(n->y);
        out.mesh.positions.push_back(n->z);
        out.mesh.colors.push_back(color[0]);
        out.mesh.colors.push_back(color[1]);
        out.mesh.colors.push_back(color[2]);
        out.mesh.colors.push_back(255);
        out.lift.push_back(n->lift);
    }
}

// Triángulos entre dos líneas con listas de nodos distintas, mezclando por p (sin grietas).
void stitch(const Line& lo, const Line& hi, const StageZone& zone,
            const std::vector<std::array<unsigned char, 3>>& strip_rgb, StageNearBuffers& out) {
    std::size_t i = 0;
    std::size_t j = 0;
    const std::size_t na = lo.nodes.size();
    const std::size_t nb = hi.nodes.size();
    while (i + 1 < na || j + 1 < nb) {
        bool advance_lo = false;
        if (j + 1 >= nb) {
            advance_lo = true;
        } else if (i + 1 >= na) {
            advance_lo = false;
        } else {
            advance_lo = lo.nodes[i + 1].p <= hi.nodes[j + 1].p;
        }
        if (advance_lo) {
            emit_face(lo.nodes[i], lo.nodes[i + 1], hi.nodes[j], zone, strip_rgb, out);
            ++i;
        } else {
            emit_face(lo.nodes[i], hi.nodes[j + 1], hi.nodes[j], zone, strip_rgb, out);
            ++j;
        }
    }
}

// Tira de la zona de un triángulo del núcleo (o −1).
int zone_strip(const sim::StageTriangle& t, const StageZone& zone) {
    const auto col = [&](std::uint32_t v) { return static_cast<int>(v % zone.per); };
    const int a = col(t.a);
    const int b = col(t.b);
    const int c = col(t.c);
    const int lo = std::min({a, b, c});
    const int hi = std::max({a, b, c});
    if (lo < zone.first || hi > zone.last || hi - lo != 1) {
        return -1;
    }
    return lo - zone.first;
}

} // namespace

StageZone stage_zone(const sim::StageTrack& track, const sim::StageGround& ground) {
    StageZone zone;
    if (!track.roughness().active() || ground.vertices_per_section() < 8) {
        return zone;
    }
    zone.per = ground.vertices_per_section();
    zone.ditch = (static_cast<int>(zone.per) - (sim::kStageCoreVertices + 2)) / 2;
    // 0,25 m más el error de cuerda del borde del arcén (hasta kStageChordEdge hacia dentro entre
    // dos secciones) y un tramo de cuneta de margen: así la parte B vale 0 en todo el borde.
    const int reach = static_cast<int>(std::ceil((kNearZoneMargin + sim::kStageChordEdge) /
                                                     (sim::kStageDitchWidth / zone.ditch) -
                                                 1e-9)) +
                      1;
    zone.first = zone.ditch + 1 - reach;
    zone.last = zone.ditch + sim::kStageCoreVertices + reach;
    zone.active = true;
    return zone;
}

void split_zone_triangles(const sim::StageGround& ground, const StageZone& zone,
                          const std::uint32_t* triangles, std::size_t count,
                          std::vector<std::uint32_t>& rest, std::vector<std::uint32_t>& in_zone) {
    rest.clear();
    in_zone.clear();
    for (std::size_t n = 0; n < count; ++n) {
        const bool zoned = zone.active && zone_strip(ground.triangles()[triangles[n]], zone) >= 0;
        (zoned ? in_zone : rest).push_back(triangles[n]);
    }
}

StageNear::StageNear(const sim::StageTrack& track, const sim::StageGround& ground,
                     const StagePalette& palette, const StageLookStyle& style)
    : track_(track), ground_(ground), palette_(palette), style_(style) {
    zone_ = stage_zone(track, ground);
    if (!zone_.active || ground.sections().size() < 2) {
        zone_.active = false;
        return;
    }
    const auto strips = static_cast<std::size_t>(zone_.strips());
    info_.assign((ground.sections().size() - 1) * strips, StripInfo{});
    for (const sim::StageTriangle& t : ground.triangles()) {
        const int strip = zone_strip(t, zone_);
        if (strip < 0 || t.section + 1 >= ground.sections().size()) {
            continue;
        }
        info_[t.section * strips + static_cast<std::size_t>(strip)] =
            StripInfo{true, t.surface, t.look};
    }
    for (std::size_t i = 0; i + 1 < ground.sections().size(); ++i) {
        std::size_t present = 0;
        for (std::size_t j = 0; j < strips; ++j) {
            present += info_[i * strips + j].present ? 1 : 0;
        }
        if (present > 0 && present < strips) {
            missing_strips_ += strips - present;
        }
    }
}

bool StageNear::intervals(const std::uint32_t* triangles, std::size_t count, std::uint32_t& first,
                          std::uint32_t& last) const {
    bool any = false;
    for (std::size_t n = 0; n < count; ++n) {
        const sim::StageTriangle& t = ground_.triangles()[triangles[n]];
        if (zone_strip(t, zone_) < 0) {
            continue;
        }
        first = any ? std::min(first, t.section) : t.section;
        last = any ? std::max(last, t.section) : t.section;
        any = true;
    }
    return any;
}

bool StageNear::build_interval(std::uint32_t i, StageNearBuffers& out) const {
    if (!zone_.active || i + 1 >= ground_.sections().size()) {
        return false;
    }
    const auto strips = static_cast<std::size_t>(zone_.strips());
    std::vector<std::array<unsigned char, 3>> strip_rgb(strips);
    for (std::size_t j = 0; j < strips; ++j) {
        const StripInfo& info = info_[i * strips + j];
        if (!info.present) {
            return false;
        }
        strip_rgb[j] = stage_core_rgb(palette_, style_, info.surface, info.look);
    }
    const IntervalBuilder b(track_, ground_, zone_, i);
    if (!(b.ds > 0.0)) {
        return false;
    }
    // Los baches del intervalo, con su nodo, por s.
    std::vector<BumpNode> bumps;
    std::uint32_t first = 0;
    std::uint32_t end = 0;
    const sim::StageRoughness& rough = track_.roughness();
    rough.bump_range(b.s0, b.s0 + b.ds, first, end);
    for (std::uint32_t k = first; k < end; ++k) {
        const sim::StageBump& bump = rough.bumps()[k];
        BumpNode node;
        if (bump.depth != 0.0 && bump.s >= b.s0 && bump.s < b.s0 + b.ds && b.locate(bump, node)) {
            bumps.push_back(node);
        }
    }
    // Líneas: u uniformes (menos las de menos de kNearMergeDistance de un bache), las de los
    // baches y las dos secciones.
    const int steps = std::max(1, static_cast<int>(std::ceil(b.ds / kNearStepS - 1e-9)));
    std::vector<double> us;
    for (int k = 1; k < steps; ++k) {
        const double u = static_cast<double>(k) / steps;
        bool close = false;
        for (const BumpNode& n : bumps) {
            close = close || std::abs(u - n.u) * b.ds < kNearMergeDistance;
        }
        if (!close) {
            us.push_back(u);
        }
    }
    for (const BumpNode& n : bumps) {
        us.push_back(n.u);
    }
    std::sort(us.begin(), us.end());
    const std::vector<BumpNode> none;
    Line previous = b.line(0.0, none);
    for (std::size_t k = 0; k <= us.size(); ++k) {
        const double u = k < us.size() ? us[k] : 1.0;
        std::vector<BumpNode> here;
        for (const BumpNode& n : bumps) {
            if (n.u == u) {
                here.push_back(n);
            }
        }
        Line next = b.line(u, here);
        stitch(previous, next, zone_, strip_rgb, out);
        previous = std::move(next);
    }
    return true;
}

void StageNearCache::reset(const StageNear* near_mesh, const StageChunks* chunks,
                           const std::vector<std::vector<std::uint32_t>>& zone_lists) {
    near_ = near_mesh;
    boxes_ = chunks;
    chunks_.clear();
    order_.clear();
    cursor_ = 0;
    intervals_built_ = 0;
    chunks_.resize(zone_lists.size());
    for (std::size_t i = 0; i < zone_lists.size(); ++i) {
        Chunk& c = chunks_[i];
        c.has = near_ != nullptr && near_->zone().active &&
                near_->intervals(zone_lists[i].data(), zone_lists[i].size(), c.first, c.last);
        c.next = c.first;
    }
}

void StageNearCache::begin(double eye_x, double eye_z, Update& out) {
    order_.clear();
    cursor_ = 0;
    if (boxes_ == nullptr) {
        return;
    }
    std::vector<std::pair<double, int>> wanted;
    for (std::size_t i = 0; i < chunks_.size(); ++i) {
        Chunk& c = chunks_[i];
        if (!c.has) {
            continue;
        }
        const double d = StageChunks::distance(boxes_->core()[i], eye_x, eye_z);
        if (d > kNearKeepDistance && (c.ready || c.started)) {
            c = Chunk{c.first, c.last, c.first, true, false, false, StageNearBuffers{}};
            out.released.push_back(static_cast<int>(i));
        } else if (d <= kNearBuildDistance && !c.ready) {
            wanted.emplace_back(d, static_cast<int>(i));
        }
    }
    std::sort(wanted.begin(), wanted.end());
    for (const auto& w : wanted) {
        order_.push_back(w.second);
    }
}

bool StageNearCache::step(Update& out) {
    if (near_ == nullptr || cursor_ >= order_.size()) {
        return false;
    }
    const int index = order_[cursor_];
    Chunk& c = chunks_[static_cast<std::size_t>(index)];
    c.started = true;
    near_->build_interval(c.next, c.buffers);
    ++c.next;
    ++intervals_built_;
    if (c.next > c.last) {
        c.ready = true;
        out.completed.push_back(index);
        ++cursor_;
    }
    return true;
}

void StageNearCache::build_all(double eye_x, double eye_z, Update& out) {
    begin(eye_x, eye_z, out);
    while (step(out)) {
    }
}

void StageNearCache::finish(int i) {
    chunks_[static_cast<std::size_t>(i)].buffers = StageNearBuffers{};
}

int StageNearCache::ready_count() const {
    int n = 0;
    for (const Chunk& c : chunks_) {
        n += c.ready ? 1 : 0;
    }
    return n;
}

} // namespace rally::platform
