#pragma once

#include "platform/stage_chunks.h"
#include "platform/stage_mesh.h"
#include "platform/stage_surface.h"
#include "sim/stage_ground.h"
#include "sim/stage_track.h"
#include "sim/test_zone.h"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace rally::platform {

// Malla cercana de la parte B de la capa de irregularidad (tarea irregularidad-b-dibujo, lote 8):
// los baches, las roderas, el caballón y la banda media dibujados con la misma función de la que
// sale lo que nota la rueda (sim::stage_rough_parts). Sin raylib: la construcción va en búferes de
// CPU y la subida a la GPU es de StageNearDraw.
//
// La malla cercana sustituye a las tiras del núcleo donde hay parte B (la «zona»), no se suma: un
// hoyo debajo de la calzada del núcleo no se vería. Es una subdivisión de las mismas tiras (dos
// triángulos entre dos secciones y dos columnas del núcleo): el nodo (u, v) de una tira está en el
// triángulo del núcleo que pisa la rueda, así que la altura base es exacta y los bordes y colores
// son los de siempre.

// Pasos de la malla (m): a lo largo de s y a lo ancho de cada tira. Cada bache pone además una
// línea en s y un nodo en t en su centro (con ±1 mm de la función, el criterio 1 del prompt:
// con los pasos solos, el pico de un bache de 0,6 × 0,5 m se quedaría en un 56 % de su hondo).
inline constexpr double kNearStepS = 0.15;
inline constexpr double kNearStepT = 0.10;
// Radio de la malla cercana y hasta dónde se dibuja entera: la parte B se apaga entre
// kNearFadeStart y kNearRadius (el shader), así que en el radio la malla coincide con el núcleo.
inline constexpr double kNearRadius = 60.0;
inline constexpr double kNearFadeStart = 45.0;
// Caché de trozos (StageDraw): se piden los trozos a menos de kNearBuildDistance del ojo (en
// planta, a su caja), el más cercano primero, con un presupuesto de CPU por fotograma; se sueltan a
// más de kNearKeepDistance. A 120 km/h y 60 fps el ojo avanza 0,56 m por fotograma.
inline constexpr double kNearBuildDistance = 85.0;
inline constexpr double kNearKeepDistance = 140.0;
inline constexpr double kNearBudgetMs = 1.5;
// Hasta dónde llega la parte B más allá del arcén (sim/stage_roughness.cpp: on_core).
inline constexpr double kNearZoneMargin = 0.25;
// Un nodo a menos de esto (m) de otro de un bache se quita.
inline constexpr double kNearMergeDistance = 0.03;

// Colores de las partes: el tinte se aplica al color del núcleo (multiplicando y aclarando).
inline constexpr double kNearHoleFull = 0.05;     // hondo (m) con el tinte entero del hoyo
inline constexpr double kNearHoleDarken = 0.40;   // el hoyo, hasta ×(1 − esto)
inline constexpr double kNearMoundFull = 0.05;    // alto (m) con el tinte entero del lomo
inline constexpr double kNearMoundLighten = 0.25; // el lomo, hacia el blanco
inline constexpr double kNearRutFull = 0.04;      // hondo (m) con el tinte entero de la rodada
inline constexpr double kNearRutDarken[3] = {0.14, 0.18, 0.22}; // rodada: más oscura y cálida
inline constexpr double kNearRidgeFull = 0.012; // alto (m) con el tinte entero del caballón
inline constexpr double kNearRidgeLighten = 0.15;

// Las columnas del núcleo que entran en la zona: de `first` a `last` (ambas incluidas), por
// sección: la cuneta hasta kNearZoneMargin más allá del arcén, el núcleo (5 columnas) y la otra
// cuneta. Las tiras de la zona son las que van entre dos columnas consecutivas de ese rango.
struct StageZone {
    bool active = false;
    int first = 0;
    int last = 0;
    int ditch = 0; // tramos de cuneta por lado
    std::size_t per = 0;
    int strips() const { return last - first; }
};

// La zona del tramo: vacía (active = false) sin parte B.
StageZone stage_zone(const sim::StageTrack& track, const sim::StageGround& ground);

// Reparte los triángulos `triangles` (índices en ground.triangles()) en los de la zona y el resto,
// conservando el orden. Sin zona activa, todo es resto.
void split_zone_triangles(const sim::StageGround& ground, const StageZone& zone,
                          const std::uint32_t* triangles, std::size_t count,
                          std::vector<std::uint32_t>& rest, std::vector<std::uint32_t>& in_zone);

// Malla cercana: triángulos sueltos (sombreado plano, como el núcleo) y, por vértice, lo que la
// parte B sube la superficie (m): el shader lo apaga hacia el borde del radio. Las posiciones
// llevan la altura entera.
struct StageNearBuffers {
    StageMeshBuffers mesh;
    std::vector<float> lift;
    void clear() {
        mesh.positions.clear();
        mesh.colors.clear();
        mesh.indices.clear();
        mesh.indexed = false;
        lift.clear();
    }
};

class StageNear {
public:
    // `track` y `ground` tienen que vivir mientras se use. Reserva memoria: al cargar.
    StageNear(const sim::StageTrack& track, const sim::StageGround& ground,
              const StagePalette& palette, const StageLookStyle& style = StageLookStyle{});

    const StageZone& zone() const { return zone_; }
    // Intervalos de sección (entre la sección i y la i + 1) con alguna tira de la zona de los
    // triángulos `triangles`: [first, last] incluidos. false si no hay.
    bool intervals(const std::uint32_t* triangles, std::size_t count, std::uint32_t& first,
                   std::uint32_t& last) const;
    // Añade a `out` la malla del intervalo i: tiras de la zona, líneas en s cada kNearStepS (más
    // una en cada bache), nodos cada kNearStepT. Un intervalo sin sus tiras da false y no añade
    // nada.
    bool build_interval(std::uint32_t i, StageNearBuffers& out) const;
    // Tiras de la zona que faltan (por abanicos): para los tests, 0 en los tramos de hoy.
    std::size_t missing_strips() const { return missing_strips_; }

private:
    struct StripInfo {
        bool present = false;
        sim::Surface surface = sim::Surface::Dirt;
        sim::StageLook look = sim::StageLook::Road;
    };
    const sim::StageTrack& track_;
    const sim::StageGround& ground_;
    StagePalette palette_;
    StageLookStyle style_;
    StageZone zone_;
    std::vector<StripInfo> info_; // por intervalo y tira
    std::size_t missing_strips_ = 0;
};

// Líneas de salida, de parciales y de meta sobre la capa (la parte B las sube y las baja): como
// build_stage_lines, pero con filas cada kNearLineStep en s y en t, la subida de la parte B de cada
// vértice como atributo (NearShader) y kStageLineLift más. Sin parte B, vacío: las líneas son las
// de siempre.
inline constexpr double kNearLineStep = 0.10;
void build_near_lines(const sim::StageTrack& track, const StageSurface& surface,
                      const sim::TestZone& noise, StageNearBuffers& out);

// Tiras de color de las roderas más allá del radio de la malla cercana: dos por pasada, del ancho
// de la rodada, con un vértice cada kNearRutStep de s, donde la rodada tiene hondo. Color de la
// calzada oscurecido por el hondo (el mismo tinte que la malla cercana). Sin parte B, vacío.
inline constexpr double kNearRutStep = 1.0;
void build_rut_strips(const sim::StageTrack& track, const StageSurface& surface,
                      const StagePalette& palette, const StageLookStyle& style,
                      StageMeshBuffers& out);

// Caché de trozos cercanos, sin ventana (irregularidad-b-dibujo): qué trozos del núcleo se piden,
// en qué orden se construyen y cuáles se sueltan, según el ojo. No lee el reloj: el que la llama
// da un intervalo por vez (step) y decide cuándo parar; así se prueba siempre igual. La subida a
// la GPU es de StageDraw.
class StageNearCache {
public:
    struct Update {
        std::vector<int> completed; // trozos que acaban de terminar (sus búferes siguen vivos)
        std::vector<int> released;  // trozos soltados por lejanos
        void clear() {
            completed.clear();
            released.clear();
        }
    };
    StageNearCache() = default;
    // `chunks`: los trozos del núcleo; `lists`: sus triángulos de la zona (uno por trozo).
    void reset(const StageNear* near_mesh, const StageChunks* chunks,
               const std::vector<std::vector<std::uint32_t>>& zone_lists);
    // Fija el ojo: suelta los lejanos y ordena los que hay que construir, el más cercano primero.
    void begin(double eye_x, double eye_z, Update& out);
    // Construye un intervalo del trozo más prioritario. false si no hay nada pendiente.
    bool step(Update& out);
    // Construye todo lo pendiente (las capturas, sin presupuesto).
    void build_all(double eye_x, double eye_z, Update& out);

    std::size_t size() const { return chunks_.size(); }
    bool has(int i) const { return chunks_[static_cast<std::size_t>(i)].has; }
    bool ready(int i) const { return chunks_[static_cast<std::size_t>(i)].ready; }
    StageNearBuffers& buffers(int i) { return chunks_[static_cast<std::size_t>(i)].buffers; }
    // El trozo ya está subido: se sueltan sus búferes.
    void finish(int i);
    int ready_count() const;
    std::int64_t intervals_built() const { return intervals_built_; }

private:
    struct Chunk {
        std::uint32_t first = 0;
        std::uint32_t last = 0;
        std::uint32_t next = 0;
        bool has = false;
        bool ready = false;
        bool started = false;
        StageNearBuffers buffers;
    };
    const StageNear* near_ = nullptr;
    const StageChunks* boxes_ = nullptr;
    std::vector<Chunk> chunks_;
    std::vector<int> order_;
    std::size_t cursor_ = 0;
    std::int64_t intervals_built_ = 0;
};

} // namespace rally::platform
