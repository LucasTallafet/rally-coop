#pragma once

#include "platform/camera_space.h"
#include "platform/draw_time_stats.h"
#include "platform/near_grid.h"
#include "platform/stage_chunks.h"
#include "platform/stage_mesh.h"
#include "platform/stage_near_draw.h"
#include "platform/stage_near_mesh.h"
#include "platform/stage_surface.h"
#include "sim/stage_ground.h"
#include "sim/stage_track.h"
#include "sim/test_zone.h"

#include <raylib.h>

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace rally::platform {

// Dibujo del tramo (tarea tramo-dibujo, lote 5; mensajes/lote-5.md §2.6) con la geometría de la
// física: la StageGround que construye es la de SimWorld (misma función, mismos argumentos) y su
// hash se compara con el de la simulación.
//
// - El terreno, una malla por baldosa, y el núcleo, una malla por tramo de ~64 m de s, con un
//   color por triángulo (superficie y aspecto); solo los trozos a menos de kStageDrawDistance del
//   ojo, y a cualquier distancia, también junto al ojo (bordes-dibujo, lote 7): los bordes entre
//   superficies están donde están en la geometría, sin costura. El núcleo va con desplazamiento
//   de polígonos: gana al terreno, que está 5 mm bajo su borde. Las muestras sin colisión no se
//   dibujan. Hasta el lote 6 cerca del ojo (30 m) se dibujaba la rejilla en anillo de ZoneDraw con
//   un color por celda de 0,25 m, y los bordes salían en dientes. Sin ella, el microrrelieve h de
//   la rueda (mm) ya no se ve en el tramo (docs/02 §6.6).
// - Líneas de salida, de cada parcial y de meta sobre el núcleo.
// - Parte B de la capa de irregularidad (irregularidad-b-dibujo, lote 8; stage_near_mesh.h): si el
//   tramo la tiene, las tiras del núcleo de la zona (calzada, arcenes y 0,3 m de cuneta) van en una
//   malla aparte por trozo; hasta kNearRadius del ojo las sustituye la malla cercana (baches,
//   roderas y banda media con la función de la rueda) y más lejos se dibujan como siempre. Sin
//   parte B (o con U), nada de esto existe y el dibujo es el de antes.
// El paisaje más allá de la franja del terreno es de la fase 6.
// Las mallas subidas no guardan copia en RAM de sus vértices (mallas-ram, lote 9; ver
// upload_without_cpu_copy): de las baldosas solo quedan los índices.
class StageDraw {
public:
    // Necesita la ventana abierta (shaders).
    StageDraw();
    ~StageDraw();
    StageDraw(const StageDraw&) = delete;
    StageDraw& operator=(const StageDraw&) = delete;

    // Construye las mallas. `track` tiene que vivir mientras se dibuje. Calcula
    // StageGround::build(track) y comprueba su hash con `expected_ground_hash`
    // (SimWorld::stage_ground_hash()): si no coincide, false con los dos valores en `error` y
    // no dibuja nada. Tarda (unos segundos con lazadas): al cargar.
    bool build(const sim::StageTrack& track, std::uint64_t expected_ground_hash,
               std::string& error);
    bool built() const { return built_; }

    // Dentro de BeginMode3D, relativo a `origin`, como ZoneDraw::draw; `eye` es el ojo en el
    // mundo. `distance`: hasta dónde se dibujan los trozos (en planta, desde el ojo); la vista de
    // todo el tramo pasa la suya y no pide la malla cercana. La malla cercana se construye por
    // intervalos con un presupuesto de CPU por fotograma (kNearBudgetMs).
    void draw(const Vec3d& eye, const Vec3d& origin, double distance = kStageDrawDistance);

    // Construye ya todos los trozos cercanos que pide `eye`, sin presupuesto (las capturas de
    // --stage-shot y el calentamiento del banco).
    void fill_near(const Vec3d& eye);

    // Diagnóstico (--stage-shot --stage-layers): qué capas se dibujan. Quitando una se ve quién
    // dibuja cada píxel.
    enum Layer : unsigned { kLayerCore = 2, kLayerTiles = 4, kLayerLines = 8 };
    void set_layers(unsigned mask) { layers_ = mask; }

    // Altura del suelo del tramo (núcleo y terreno) en (x, z); false sin suelo.
    bool ground_height(double x, double z, double& y) const;

    // CPU del último draw() y estadísticas, en ms.
    double last_cpu_ms() const { return stats_.last(); }
    double mean_cpu_ms() const { return stats_.mean(); }
    double max_cpu_ms() const { return stats_.max(); }
    void reset_totals() { stats_.reset_totals(); }
    double total_mean_ms() const { return stats_.total_mean(); }
    double total_max_ms() const { return stats_.total_max(); }
    // Del último draw(): los trozos y los triángulos dibujados.
    int last_chunks() const { return chunks_drawn_; }
    std::int64_t last_triangles() const { return triangles_drawn_; }
    // Totales de la construcción.
    int chunk_count() const { return static_cast<int>(core_meshes_.size() + tile_meshes_.size()); }
    std::int64_t triangle_total() const { return triangle_total_; }
    std::size_t gpu_bytes() const { return gpu_bytes_ + near_bytes(); }
    // Lo que de las mallas sigue en RAM después de subirlas: los índices.
    std::size_t kept_bytes() const { return index_bytes_; }

    const StageSurface* surface() const { return surface_.get(); }

    // Parte B de la capa (irregularidad-b-dibujo). Sin ella, near_active() es false.
    bool near_active() const { return near_ != nullptr && near_->zone().active; }
    // Trozos cercanos listos, el máximo que llegó a haber a la vez, sus triángulos y su memoria.
    int near_ready() const { return cache_.ready_count(); }
    int near_ready_peak() const { return near_ready_peak_; }
    std::int64_t near_triangles() const;
    std::size_t near_bytes() const;
    // Intervalos construidos desde build() y ms que costaron dentro de draw().
    std::int64_t near_intervals_built() const { return cache_.intervals_built(); }
    double near_build_ms() const { return near_build_ms_; }
    // Fotogramas de draw() con la malla cercana a menos de kNearRadius sin terminar.
    std::int64_t near_late_frames() const { return near_late_frames_; }

private:
    void unload();
    Mesh upload(const StageMeshBuffers& buffers);
    // Sube los trozos cercanos terminados y suelta los soltados.
    void apply_near(StageNearCache::Update& update);
    void update_near(const Vec3d& eye);

    ClipShader clip_;
    PolygonOffset offset_;
    NearShader near_shader_;
    const sim::StageTrack* track_ = nullptr;
    sim::TestZone noise_;
    sim::StageGround ground_;
    std::unique_ptr<StageSurface> surface_;
    StageChunks chunks_;
    std::vector<Mesh> core_meshes_; // en el orden de chunks_.core()
    std::vector<Mesh> tile_meshes_; // en el orden de chunks_.tiles(); vacía sin celdas
    Mesh lines_{};
    // Parte B: la zona de cada trozo del núcleo (con recorte), la malla cercana de cada uno, las
    // líneas con subida y las tiras de las roderas lejanas.
    std::unique_ptr<StageNear> near_;
    StageNearCache cache_;
    std::vector<Mesh> zone_meshes_;
    std::vector<Mesh> near_meshes_;
    Mesh near_lines_{};
    Mesh rut_strips_{};
    StageNearCache::Update update_;
    int near_ready_peak_ = 0;
    double near_build_ms_ = 0.0;
    std::int64_t near_late_frames_ = 0;
    std::vector<int> core_selected_;
    std::vector<int> tiles_selected_;
    bool built_ = false;
    unsigned layers_ = kLayerCore | kLayerTiles | kLayerLines;

    DrawTimeStats stats_;
    int chunks_drawn_ = 0;
    std::int64_t triangles_drawn_ = 0;
    std::int64_t triangle_total_ = 0;
    std::size_t gpu_bytes_ = 0;
    std::size_t index_bytes_ = 0;
};

} // namespace rally::platform
