#include "platform/stage_draw.h"

#include "platform/stage_checked.h"
#include "platform/stage_look.h"
#include "platform/zone_draw.h"

#include <rlgl.h>

#include <algorithm>
#include <chrono>
#include <cstring>
#include <utility>

namespace rally::platform {

namespace {

StagePalette palette() {
    StagePalette p{};
    for (int s = 0; s < sim::kSurfaceCount; ++s) {
        const Color c = surface_color(static_cast<sim::Surface>(s));
        p[static_cast<std::size_t>(s)] = {c.r, c.g, c.b};
    }
    return p;
}

} // namespace

StageDraw::StageDraw() = default;

StageDraw::~StageDraw() { unload(); }

void StageDraw::unload() {
    for (std::vector<Mesh>* meshes : {&core_meshes_, &tile_meshes_, &zone_meshes_, &near_meshes_}) {
        for (Mesh& mesh : *meshes) {
            if (mesh.vertexCount > 0) {
                UnloadMesh(mesh);
            }
        }
        meshes->clear();
    }
    for (Mesh* mesh : {&lines_, &near_lines_, &rut_strips_}) {
        if (mesh->vertexCount > 0) {
            UnloadMesh(*mesh);
        }
        *mesh = Mesh{};
    }
    near_.reset();
    cache_ = StageNearCache{};
    near_ready_peak_ = 0;
    near_build_ms_ = 0.0;
    near_late_frames_ = 0;
    surface_.reset();
    built_ = false;
    triangle_total_ = 0;
    gpu_bytes_ = 0;
}

Mesh StageDraw::upload(const StageMeshBuffers& buffers) {
    Mesh mesh{};
    const std::size_t count = buffers.vertex_count();
    if (count == 0 || buffers.triangle_count() == 0) {
        return mesh;
    }
    mesh.vertexCount = static_cast<int>(count);
    mesh.triangleCount = static_cast<int>(buffers.triangle_count());
    mesh.vertices = static_cast<float*>(MemAlloc(static_cast<unsigned int>(count * 12)));
    mesh.colors = static_cast<unsigned char*>(MemAlloc(static_cast<unsigned int>(count * 4)));
    std::memcpy(mesh.vertices, buffers.positions.data(), count * 12);
    std::memcpy(mesh.colors, buffers.colors.data(), count * 4);
    gpu_bytes_ += count * 16;
    if (buffers.indexed) {
        mesh.indices = static_cast<unsigned short*>(
            MemAlloc(static_cast<unsigned int>(buffers.indices.size() * 2)));
        std::memcpy(mesh.indices, buffers.indices.data(), buffers.indices.size() * 2);
        gpu_bytes_ += buffers.indices.size() * 2;
    }
    UploadMesh(&mesh, false);
    triangle_total_ += mesh.triangleCount;
    return mesh;
}

bool StageDraw::build(const sim::StageTrack& track, std::uint64_t expected_ground_hash,
                      std::string& error) {
    unload();
    track_ = &track;
    if (!build_checked_ground(track, expected_ground_hash, ground_, error)) {
        return false;
    }
    surface_ = std::make_unique<StageSurface>(ground_);
    chunks_ = StageChunks::build(ground_);
    const StagePalette colors = palette();
    StageMeshBuffers buffers;
    near_ = std::make_unique<StageNear>(track, ground_, colors);
    std::vector<std::vector<std::uint32_t>> zone_lists;
    for (const StageChunk& chunk : chunks_.core()) {
        const std::uint32_t* list = chunks_.core_triangles().data() + chunk.first;
        if (near_->zone().active) {
            // Con parte B, las tiras de la zona salen del núcleo: la malla cercana las sustituye
            // dentro del radio y, fuera, se dibujan como siempre (en su propia malla, con recorte).
            std::vector<std::uint32_t> rest;
            std::vector<std::uint32_t> in_zone;
            split_zone_triangles(ground_, near_->zone(), list, chunk.count, rest, in_zone);
            build_core_mesh(ground_, rest.data(), rest.size(), colors, buffers);
            core_meshes_.push_back(upload(buffers));
            build_core_mesh(ground_, in_zone.data(), in_zone.size(), colors, buffers);
            zone_meshes_.push_back(upload(buffers));
            zone_lists.push_back(std::move(in_zone));
        } else {
            build_core_mesh(ground_, list, chunk.count, colors, buffers);
            core_meshes_.push_back(upload(buffers));
        }
    }
    for (std::size_t i = 0; i < chunks_.tiles().size(); ++i) {
        build_tile_mesh(*surface_, i, colors, buffers);
        tile_meshes_.push_back(upload(buffers));
    }
    build_stage_lines(track, *surface_, noise_, buffers);
    lines_ = upload(buffers);
    if (near_->zone().active) {
        near_meshes_.assign(zone_lists.size(), Mesh{});
        cache_.reset(near_.get(), &chunks_, zone_lists);
        StageNearBuffers lines;
        build_near_lines(track, *surface_, noise_, lines);
        std::size_t bytes = 0;
        near_lines_ = upload_near_mesh(lines, bytes);
        build_rut_strips(track, *surface_, colors, StageLookStyle{}, buffers);
        rut_strips_ = upload(buffers);
    }
    chunks_.reserve_selection(core_selected_, tiles_selected_);
    built_ = true;
    return true;
}

bool StageDraw::ground_height(double x, double z, double& y) const {
    if (!built_) {
        return false;
    }
    const StageHit hit = surface_->query(x, z);
    y = hit.y;
    return hit.valid;
}

std::int64_t StageDraw::near_triangles() const {
    std::int64_t triangles = 0;
    for (const Mesh& mesh : near_meshes_) {
        triangles += mesh.triangleCount;
    }
    return triangles;
}

std::size_t StageDraw::near_bytes() const {
    std::size_t bytes = 0;
    for (const Mesh& mesh : near_meshes_) {
        bytes += static_cast<std::size_t>(mesh.vertexCount) * 24;
    }
    return bytes;
}

void StageDraw::apply_near(StageNearCache::Update& update) {
    for (const int i : update.released) {
        Mesh& mesh = near_meshes_[static_cast<std::size_t>(i)];
        if (mesh.vertexCount > 0) {
            UnloadMesh(mesh);
        }
        mesh = Mesh{};
    }
    for (const int i : update.completed) {
        std::size_t bytes = 0;
        near_meshes_[static_cast<std::size_t>(i)] = upload_near_mesh(cache_.buffers(i), bytes);
        cache_.finish(i);
    }
    near_ready_peak_ = std::max(near_ready_peak_, cache_.ready_count());
    update.clear();
}

void StageDraw::fill_near(const Vec3d& eye) {
    if (!near_active()) {
        return;
    }
    update_.clear();
    cache_.build_all(eye.x, eye.z, update_);
    apply_near(update_);
}

void StageDraw::update_near(const Vec3d& eye) {
    using Clock = std::chrono::steady_clock;
    const Clock::time_point start = Clock::now();
    update_.clear();
    cache_.begin(eye.x, eye.z, update_);
    // Un intervalo cada vez hasta gastar el presupuesto; los terminados se suben al final.
    while (cache_.step(update_)) {
        const double spent =
            std::chrono::duration<double, std::milli>(Clock::now() - start).count();
        if (spent >= kNearBudgetMs) {
            break;
        }
    }
    apply_near(update_);
    near_build_ms_ += std::chrono::duration<double, std::milli>(Clock::now() - start).count();
}

void StageDraw::draw(const Vec3d& eye, const Vec3d& origin, double distance) {
    using Clock = std::chrono::steady_clock;
    const Clock::time_point start = Clock::now();
    if (!built_) {
        return;
    }
    rlDrawRenderBatchActive();
    // La vista de todo el tramo (distance mayor) no pide la malla cercana.
    const bool follow = near_active() && distance <= kStageDrawDistance;
    if (follow) {
        update_near(eye);
    }
    chunks_.select_tiles(eye.x, eye.z, distance, tiles_selected_);
    chunks_.select_core(eye.x, eye.z, distance, core_selected_);
    const Vec3d ground_origin{ground_.origin_x(), ground_.origin_y(), ground_.origin_z()};
    // Las mallas van en float relativo al origen del suelo: el desplazamiento al origen del
    // render se resta en doble.
    const Vec3d shifted_origin{origin.x - ground_origin.x, origin.y - ground_origin.y,
                               origin.z - ground_origin.z};
    const Vec3d shifted_eye{eye.x - ground_origin.x, eye.y - ground_origin.y,
                            eye.z - ground_origin.z};
    triangles_drawn_ = 0;
    chunks_drawn_ = 0;
    constexpr auto far_radius = static_cast<float>(kStageNearClipRadius);
    constexpr auto near_radius = static_cast<float>(kNearRadius);
    for (const int i : tiles_selected_) {
        const Mesh& mesh = tile_meshes_[static_cast<std::size_t>(i)];
        if (mesh.vertexCount > 0 && (layers_ & kLayerTiles) != 0) {
            clip_.draw(mesh, shifted_origin, far_radius, 1.0f, shifted_eye);
            triangles_drawn_ += mesh.triangleCount;
            ++chunks_drawn_;
        }
    }
    // El núcleo gana al terreno, que queda 5 mm bajo su borde.
    offset_.set(-1.0f, -1.0f);
    bool late = false;
    for (const int i : core_selected_) {
        const Mesh& mesh = core_meshes_[static_cast<std::size_t>(i)];
        if (mesh.vertexCount > 0 && (layers_ & kLayerCore) != 0) {
            clip_.draw(mesh, shifted_origin, far_radius, 1.0f, shifted_eye);
            triangles_drawn_ += mesh.triangleCount;
            ++chunks_drawn_;
        }
        if (!zone_meshes_.empty() && (layers_ & kLayerCore) != 0) {
            // La zona con parte B: lejos, la del núcleo; dentro del radio, la malla cercana si
            // está lista y, si no, la del núcleo entera (nunca un hueco).
            const Mesh& zone = zone_meshes_[static_cast<std::size_t>(i)];
            const Mesh& near_mesh = near_meshes_[static_cast<std::size_t>(i)];
            const bool near_ready = follow && near_mesh.vertexCount > 0;
            if (follow && cache_.has(i) && !near_ready &&
                StageChunks::distance(chunks_.core()[static_cast<std::size_t>(i)], eye.x, eye.z) <
                    kNearRadius) {
                late = true;
            }
            if (zone.vertexCount > 0) {
                clip_.draw(zone, shifted_origin, near_ready ? near_radius : far_radius, 1.0f,
                           shifted_eye);
                triangles_drawn_ += zone.triangleCount;
                ++chunks_drawn_;
            }
            if (near_ready) {
                near_shader_.draw(near_mesh, shifted_origin, shifted_eye);
                triangles_drawn_ += near_mesh.triangleCount;
                ++chunks_drawn_;
            }
        }
    }
    offset_.off();
    near_late_frames_ += late ? 1 : 0;
    if ((layers_ & kLayerLines) != 0 && (lines_.vertexCount > 0 || near_lines_.vertexCount > 0)) {
        offset_.set(-2.0f, -2.0f);
        // Con parte B las líneas de la malla cercana (con la subida) valen dentro del radio y las
        // de siempre, más allá.
        if (lines_.vertexCount > 0) {
            clip_.draw(lines_, shifted_origin, follow ? near_radius : 0.0f, 1.0f, shifted_eye);
            triangles_drawn_ += lines_.triangleCount;
        }
        if (follow && near_lines_.vertexCount > 0) {
            near_shader_.draw(near_lines_, shifted_origin, shifted_eye);
            triangles_drawn_ += near_lines_.triangleCount;
        }
        offset_.off();
    }
    if (rut_strips_.vertexCount > 0 && (layers_ & kLayerCore) != 0) {
        offset_.set(-2.0f, -2.0f);
        clip_.draw(rut_strips_, shifted_origin, follow ? near_radius : far_radius, 1.0f,
                   shifted_eye);
        triangles_drawn_ += rut_strips_.triangleCount;
        offset_.off();
    }
    rlDrawRenderBatchActive();
    stats_.record(std::chrono::duration<double, std::milli>(Clock::now() - start).count());
}

} // namespace rally::platform
