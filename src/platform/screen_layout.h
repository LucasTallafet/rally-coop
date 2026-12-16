#pragma once

#include "platform/keys.h"
#include "platform/telemetry_history.h"

#include <array>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace rally::platform {

// Sitio fijo de cada capa del texto en pantalla, calculado sin raylib para probar que no se
// pisan (tests/platform/test_screen_layout.cpp). Cada capa tiene su rectángulo aunque esté oculta,
// así que nada se mueve al enseñar u ocultar otra.
//
// Texto: la fuente por defecto de raylib solo se ve limpia en múltiplos de 10 px. base = 10 ×
// max(1, alto / 540), en división entera (10 hasta 1079 de alto, 20 a 1080 y 1440, 40 a 2160);
// el indicador mínimo usa base + 10; la línea, base + base / 10. Geometría (márgenes, paneles,
// gráficas): escala continua s = alto / 1080. Los anchos de texto salen de platform/ui_text.

// Qué pantalla se diseña: la del juego o la de la ventana del copiloto (rally.exe --copiloto, lote
// 3). La del copiloto usa las mismas capas: indicador (el estado de la conexión), aviso de la
// ayuda, mensajes, ayuda (con solo sus teclas), F3 (sus líneas) y F1 (el mismo contador); las
// gráficas y el anillo no existen en ella y su rectángulo es vacío; en cambio tiene la tablet
// (Layer::Tablet), que no existe en la del juego.
enum class ScreenKind : std::uint8_t { Game, Copilot };

struct UiRect {
    int x = 0;
    int y = 0;
    int w = 0;
    int h = 0;
    int right() const { return x + w; }
    int bottom() const { return y + h; }
};
bool overlaps(const UiRect& a, const UiRect& b);
bool contains(const UiRect& outer, const UiRect& inner);

struct UiMetrics {
    int font = 20;     // texto normal
    int line = 22;     // salto de línea del texto normal
    int big_font = 30; // indicador mínimo
    int big_line = 33;
    double scale = 1.0; // geometría: alto / 1080
    int margin = 16;    // al borde de la pantalla
    int gap = 16;       // entre capas
    int padding = 10;   // dentro del fondo de un panel
    // v px de 1080 a esta escala, redondeado; al menos 1 si v > 0.
    int px(double v) const;
};
UiMetrics ui_metrics(int screen_height);

enum class Layer : std::uint8_t {
    Indicator,  // velocidad, selector, vueltas y prueba a ciegas: siempre visible
    HelpHint,   // «H: ayuda»: siempre visible
    Messages,   // avisos: error de F5, ajustes.txt, grabación, pausa, texto fuera de su sitio
    Help,       // H
    Debug,      // F3
    Perf,       // F1
    Graphs,     // T
    ActionRing, // anillo de progreso de la acción en curso (la tablet del copiloto), sin fondo
    Tablet,     // la tablet del copiloto (lote 6): solo en ScreenKind::Copilot, abajo y centrada
    DialsLeft, // los diales del copiloto (lote 7): a la izquierda de la tablet (principal y borrar)
    DialsRight, // y a su derecha (secundario y distancia); solo en ScreenKind::Copilot
    Profile,    // el aviso grande al cambiar de perfil de prueba (lote 10): solo en la pantalla del
                // juego, sobre los mensajes, con fondo propio y unos segundos
    Count,
};
inline constexpr int kLayerCount = static_cast<int>(Layer::Count);
std::string_view layer_name(Layer layer);
// Capas que nunca se dibujan a la vez (la ayuda tapa la depuración, el rendimiento y las gráficas
// mientras está abierta, tarea 2.5b): pueden compartir sitio. Todas las demás, no.
bool layers_exclusive(Layer a, Layer b);
// Parejas que se solapan a propósito: el anillo de las acciones se dibuja siempre, encima de la
// ayuda (con un fondo propio), y F1 (el contador de rendimiento, con su fondo) se dibuja encima de
// la tablet: a 640 × 360 mide el 75 % del alto de la pantalla y no hay tablet que no le estorbe.
// Con cualquier otra capa, ni el anillo ni la tablet se solapan (la tablet es exclusiva de la
// ayuda: mientras está abierta no se dibuja).
bool layers_overdraw(Layer a, Layer b);
// Las capas que solo existen en la ventana del copiloto (rect vacío en la pantalla del juego).
bool layer_copilot_only(Layer layer);
// Exclusivas o una dibujada encima de la otra: las únicas parejas que pueden compartir sitio.
bool layers_may_overlap(Layer a, Layer b);

inline constexpr int kMessageLines = 2;
// El aviso del perfil: el título y, debajo, qué mirar partido en líneas, todo en la fuente grande.
inline constexpr int kProfileBannerLines = 5;

// Contador de rendimiento (F1): filas de texto con columnas alineadas a la derecha y, debajo,
// la gráfica de fotogramas (platform/frame_graph).
struct PerfGeometry {
    int rows = 17;         // líneas de texto antes de la gráfica (con la vacía)
    int average_right = 0; // borde derecho de la columna de medias, desde el texto
    int max_right = 0;     // el de los máximos
    int steps_gap = 0;     // de los máximos a «N pasos»
    int graph_top = 0;     // desde el borde de arriba del texto
    int bar_width = 2;     // por fotograma
    int time_height = 125; // 0–50 ms
    int step_pixels = 4;   // por paso
    int graph_gap = 6;     // entre las partes de la gráfica
    int graph_width = 480; // FrameHistory::kCapacity × bar_width
    int graph_height = 0;  // con sus dos líneas de texto
    int graph_border = 4;  // fondo de la gráfica alrededor de las barras
};

// Gráficas de la telemetría (T): una página, con sus paneles uno debajo de otro. Encima de cada
// panel, su título y el valor de cada canal en huecos fijos (el ancho del peor caso), en las
// líneas que hagan falta.
struct GraphGeometry {
    int plot_width = kGraphColumns; // ≤ kGraphColumns: merge_columns junta las que sobran
    int plot_height = 90;
    int panel_gap = 10;
    int page_title_height = 26;
    int label_gap = 12;
};
inline constexpr int kMaxGraphHeaderItems = 8; // título y canales de un panel
struct GraphHeader {
    struct Item {
        int x = 0; // desde el borde izquierdo del panel
        int line = 0;
    };
    std::array<Item, kMaxGraphHeaderItems> items{}; // 0: título; 1..: canales
    int count = 0;
    int lines = 1;
};
// Texto de peor caso de un canal (lo que mide su hueco): "nombre -888.88" o "-888.8".
std::string graph_channel_sample(const GraphPanel& panel, const GraphChannel& channel);
std::string graph_panel_title(const GraphPanel& panel); // "título (unidad)"
GraphHeader graph_header(const GraphPanel& panel, const UiMetrics& m, int width);
// Alto de un panel (cabecera, curva y separación) y de una página entera.
int graph_panel_height(const GraphPanel& panel, const UiMetrics& m, const GraphGeometry& g);
int graph_page_height(const GraphPage& page, const UiMetrics& m, const GraphGeometry& g);

// Ayuda (H): bloques de la tabla de teclas en columnas. Cada fila es un encabezado de bloque o
// una entrada; cada entrada, la etiqueta corta de sus teclas y su mando y, alineado, el texto.
// Desde la 2.7 no cabe en una pantalla: las columnas que no caben a lo ancho pasan a la página
// siguiente (H: página siguiente y, tras la última, oculta). La fila 0 de cada página es su
// título (help_title); las celdas empiezan en la fila 1.
struct HelpCell {
    int page = 0;
    int column = 0; // dentro de su página
    int row = 0;    // desde 1: la 0 es el título
    KeyBlock block = KeyBlock::General;
    int binding = -1; // índice en key_table(); -1 en el encabezado
};
struct HelpGrid {
    int pages = 0;
    int columns = 0;      // columnas por página (las de la página más ancha)
    int rows = 0;         // filas de la columna más alta, con la del título
    int key_width = 0;    // ancho de la columna de las teclas
    int text_x = 0;       // del borde de la columna al texto
    int column_width = 0; // de la columna entera
    int column_gap = 0;
    std::vector<HelpCell> cells;
};
// Columnas de max_rows filas como mucho (con la del título) y páginas de max_width de ancho. Un
// encabezado nunca queda solo al final de una columna.
HelpGrid help_grid(std::span<const KeyBinding> table, const UiMetrics& m, int max_rows,
                   int max_width);
// Título de la página `page` (desde 0) de `pages`: "Ayuda 1/2 · H: página siguiente".
std::string help_title(int page, int pages);

// Anillo de progreso de las acciones (tarea 2.9): centrado y algo por debajo del centro (de
// partida, el centro al 62 % del alto; Lucas dirá dónde lo quiere). Su capa es el rectángulo del
// anillo y, debajo, una línea con la acción y su fase.
struct RingGeometry {
    int diameter = 0;  // exterior
    int thickness = 0; // del trazo
    int label_y = 0;   // de la línea de texto, desde el borde de arriba de la capa
};

struct ScreenLayout {
    ScreenKind kind = ScreenKind::Game;
    int width = 0;
    int height = 0;
    UiMetrics m;
    PerfGeometry perf;
    GraphGeometry graphs;
    HelpGrid help;
    RingGeometry ring;
    std::array<UiRect, kLayerCount> rects{};
    const UiRect& rect(Layer layer) const { return rects[static_cast<std::size_t>(layer)]; }
};
// Las filas de la tabla de teclas que enseña la ayuda (H): las del juego que valen en él (no Z, que
// es solo del copiloto) o las del copiloto (copilot_help_table). HelpCell::binding indexa en ella.
std::span<const KeyBinding> help_table(ScreenKind kind);
ScreenLayout layout_screen(int width, int height, ScreenKind kind = ScreenKind::Game);

// Panel de depuración (F3) a la medida. El rectángulo de Layer::Debug en ScreenLayout es siempre
// el área máxima (no cambia con el contenido); el panel que se dibuja es un rectángulo de esa área
// que sale de las líneas de ese fotograma (debug_panel_rect). Las líneas se agrupan en bloques que
// no se parten: si no caben en el alto del área, se reparten en páginas (F3: 1, 2, ... y oculto).
struct DebugBlock {
    int lines = 0; // líneas del bloque (la fila de las barras de los ejes cuenta como una)
    int width = 0; // ancho en px de la más ancha
};
struct DebugPage {
    int first_block = 0;
    int block_count = 0;
    int lines = 0; // con el título; ningún bloque se dibuja más allá de lines - 1
    int width = 0; // del contenido (la línea más ancha, el título incluido)
};
struct DebugPlan {
    int capacity = 0; // líneas que caben en el área, con el título
    std::vector<DebugPage> pages;
};
// Ancho mínimo del contenido del panel, en caracteres «8» de la fuente del momento (escala con la
// resolución). El panel sigue a la medida por encima de él. Nunca pasa del área del panel.
inline constexpr int kDebugMinChars = 56;
int debug_min_content_width(const ScreenLayout& layout);
// Ancho con el que se mide una línea del panel: el del texto con cada cifra cambiada por «8»
// (la regla de las muestras de peor caso); el «-» se mide como «+», que es más ancho. Se dibuja el
// texto real; solo cambia la medida.
int debug_text_width(std::string_view text, int font_size);
// "DEPURACIÓN (F3)" con una página y "DEPURACIÓN (F3 1/2)" con varias (page desde 0).
std::string debug_title(int page, int pages);
// Reparto voraz por bloques enteros; un bloque más largo que una página vacía se recorta.
DebugPlan plan_debug(std::span<const DebugBlock> blocks, const ScreenLayout& layout);
// El panel de esa página: alto exacto (líneas × línea + 2 × relleno), ancho = contenido + 2 ×
// relleno, ambos dentro del área máxima.
UiRect debug_panel_rect(const ScreenLayout& layout, int lines, int content_width);
// Histéresis de presentación del ancho (no de la simulación): crece al instante y baja como mucho
// una vez por segundo. El tiempo llega como argumento.
class WidthHold {
public:
    int update(int wanted, double now_s);
    void reset() { *this = WidthHold(); }

private:
    int held_ = 0;
    double changed_s_ = -1.0e9;
};

// Líneas de peor caso que cada capa tiene que poder mostrar dentro de su rectángulo (menos el
// relleno). La ayuda y las gráficas se miden con help_grid y graph_header; los mensajes se
// recortan con "..." al dibujar. Las mismas cifras que dibujan overlay.cpp, perf_counter.cpp y
// frame_graph.cpp, con 8 en cada dígito; si un texto real se sale, el overlay lo avisa.
std::span<const std::string_view> layer_samples(Layer layer, ScreenKind kind = ScreenKind::Game);
// Ancho del contenido de la capa sin el relleno (lo que mide el test).
int layer_content_width(Layer layer, const ScreenLayout& layout);
// Ancho de una fila del panel de depuración con las barras de los ejes.
int axis_bars_width(const UiMetrics& m);
int axis_bar_width(const UiMetrics& m);

} // namespace rally::platform
