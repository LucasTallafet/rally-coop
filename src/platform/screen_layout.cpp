#include "platform/screen_layout.h"

#include "platform/copilot_keys.h"
#include "platform/frame_history.h"
#include "platform/ui_text.h"

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

namespace rally::platform {

namespace {

// Peor caso de cada capa. Si cambia un texto en overlay.cpp, perf_counter.cpp o frame_graph.cpp,
// su muestra cambia aquí.
constexpr std::string_view kIndicatorSamples[] = {
    "888 km/h   adelante   vuelta 888.88 s   mejor 888.88 s   A CIEGAS · Prueba 15/15   "
    "volante [---------O---------]",
};
constexpr std::string_view kHelpHintSamples[] = {"H: ayuda"};
// Anillo de las acciones: la línea de debajo («acción · fase»); un nombre más largo se recorta.
constexpr std::string_view kRingSamples[] = {"guardar_tablet · preparar"};
// Panel de depuración: estas líneas y, entre la tercera y la cuarta, la fila de las barras de los
// ejes (kDebugBarsRow).
constexpr std::string_view kDebugSamples[] = {
    "DEPURACIÓN (F3)",
    "mando: Nintendo Switch Pro Controller (Switch Pro)",
    "gatillos: RT analógico, LT analógico   conectados: 8",
    "barras: dirección analógico, acelerador analógico, freno analógico",
    "freno de mano: 100 %   subir 888, bajar 888, recolocar 888",
    "impacto: 88.88 m/s   último que vibró: 88.88 m/s (umbral 8.8)",
    "grabación: 20261004-235959.rrec   pasos: 88888888",
    "coche: mid_awd_turbo.car (8888 kg)",
    "zona: baches de asfalto (asfalto)   pista ciega: asfalto",
    "vueltas: 888   última: 888.88 s",
    "suelo (CPU): 88.88 ms   media 88.88 ms   máx. 88.88 ms",
    "tramo: s 8888.8 / 88888 m, t -88.8 m, en carretera",
    "recolocación en s = 8888.8 m · recol. 888 · atajos 888",
    "cámara: ojo del conductor   mundo: recinto a 20 km del origen",
    "cámara: todo el tramo   mundo: tramo 88888888888888888888",
    "render: FLOAT DEL MUNDO (depuración)",
    "bosque: DrawMeshInstanced de raylib, 8888 árboles de 888 triáng.",
    "ojo: -88888.888, -88888.888, -88888.888 m",
    "asiento: alto -15 cm, adelante -15 cm, derecha -15 cm",
    "ayudas: dirección sí, ABS sí, control alto, suspensión blanda",
    "ritmo: frecuencia del monitor   sincronización vertical: sí",
    "monitor: 888.88 Hz   intervalo pedido 8, real (SDL) desconocido",
    "temporizador: de alta resolución",
    "interpolación: sí   pantalla: completa sin bordes",
    "registro: fotogramas_888.csv",
    "pasos en el fotograma: 88   alpha: 8.88",
};
// Ventana del copiloto (ScreenKind::Copilot): el estado de la conexión, F3 con sus líneas y F1,
// que es el mismo contador del juego (sus filas de simulación salen «n/d»). El indicador y el
// panel de F3 se recortan con "..." si un texto real es más largo.
// El estado y, si hay, el aviso de red (platform/link_notice) en una sola línea.
constexpr std::string_view kCopilotIndicatorSamples[] = {
    "sin conexión, reintentando",
    "conectado · red inestable: variación 888 ms, pérdida 88 %",
};
constexpr std::string_view kCopilotDebugSamples[] = {
    "DEPURACIÓN (F3)",
    "estado: sin conexión, reintentando",
    "RTT: 888.8 ms (var. 888.8 ms)   estados: 8888888",
    "llegada: σ 888.8 ms, retraso 888.8 ms, pérdida 88.8 %",
    "perdidos: 8888888   tardíos: 8888888",
    "búfer: 888 ms (objetivo 888 ms, se mantiene)",
    "edad del último estado: 888.8 ms   extrapola: sí",
    "paso del host: 88888888   mundo: 888",
    "zona: no coincide con la del conductor",
    "red simulada: mala (250 ± 80 ms, 20 %)",
    "cámara: toda la zona",
};
constexpr std::string_view kPerfSamples[] = {
    "RENDIMIENTO (F1)   8888.8 fps",
    "GPU: no disponible (sin consultas de tiempo)",
    "  instanciadas 8888.8 con 88888 instancias",
    "memoria: working set 8888.8 MB   privados 8888.8 MB",
    "render: 8888×8888   pantalla: 8888×8888",
    "GPU: muestras perdidas 8888",
    "audio: CPU 88.88 %   llamada máx. 88.88 ms   cortes 88888",
    // Las dos líneas de la gráfica de fotogramas.
    "últimos 240: 240 fuera de 88 pasos (perdidos 240, ruido 240)",
    "ajuste: sí   sin ajustar: 240   deuda: +888.888 ms",
};
// Columnas de las filas en ms: etiqueta, media, máximo y pasos por fotograma.
constexpr std::string_view kPerfRowValue = "88.88 ms";
constexpr std::string_view kPerfRowLabel = "CPU simulación";
constexpr std::string_view kPerfSteps = "88.88 pasos";

constexpr int kPerfGraphFrames = FrameHistory::kCapacity;
constexpr int kPerfMaxSteps = 12; // como frame_graph.cpp: 3 periodos a 60 Hz

// La ayuda deja entre columnas y entre la etiqueta de las teclas y su texto.
int help_text_gap(const UiMetrics& m) { return m.font; }

PerfGeometry perf_geometry(const UiMetrics& m) {
    PerfGeometry p;
    // A 20 px, las columnas en 290 y 430 (como antes de la 2.4b); escalan con la fuente.
    p.average_right =
        std::max(text_width(kPerfRowLabel, m.font) + m.font / 2 + text_width(kPerfRowValue, m.font),
                 29 * m.font / 2);
    p.max_right =
        p.average_right + std::max(text_width(kPerfRowValue, m.font) + m.font, 7 * m.font);
    p.steps_gap = m.font * 3 / 5;
    p.graph_top = p.rows * m.line + m.px(8);
    p.bar_width = std::max(1, m.px(2));
    p.time_height = m.px(125);
    p.step_pixels = std::max(1, m.px(4));
    p.graph_gap = m.px(6);
    p.graph_border = std::max(2, m.px(4));
    p.graph_width = kPerfGraphFrames * p.bar_width;
    p.graph_height = p.time_height + p.graph_gap + kPerfMaxSteps * p.step_pixels + p.graph_gap +
                     2 * m.line + p.graph_border;
    return p;
}

GraphGeometry graph_geometry(const UiMetrics& m) {
    GraphGeometry g;
    g.plot_width = std::min(kGraphColumns, m.px(kGraphColumns));
    g.plot_height = m.px(90);
    g.panel_gap = m.px(10);
    g.page_title_height = m.line + m.px(4);
    g.label_gap = m.font * 3 / 5;
    return g;
}

int samples_width(std::span<const std::string_view> samples, int font) {
    int width = 0;
    for (const std::string_view s : samples) {
        width = std::max(width, text_width(s, font));
    }
    return width;
}

int perf_content_width(const PerfGeometry& p, const UiMetrics& m) {
    return std::max({samples_width(kPerfSamples, m.font),
                     p.max_right + p.steps_gap + text_width(kPerfSteps, m.font),
                     p.graph_width + 2 * p.graph_border});
}

int perf_content_height(const PerfGeometry& p) { return p.graph_top + p.graph_height; }

int graphs_content_height(const UiMetrics& m, const GraphGeometry& g) {
    int height = 0;
    for (const GraphPage& page : default_graph_pages()) {
        height = std::max(height, graph_page_height(page, m, g));
    }
    return height;
}

} // namespace

bool overlaps(const UiRect& a, const UiRect& b) {
    return a.x < b.right() && b.x < a.right() && a.y < b.bottom() && b.y < a.bottom();
}

bool contains(const UiRect& outer, const UiRect& inner) {
    return inner.x >= outer.x && inner.y >= outer.y && inner.right() <= outer.right() &&
           inner.bottom() <= outer.bottom();
}

int UiMetrics::px(double v) const {
    const int value = static_cast<int>(std::lround(v * scale));
    return v > 0.0 ? std::max(1, value) : value;
}

UiMetrics ui_metrics(int screen_height) {
    UiMetrics m;
    m.font = 10 * std::max(1, screen_height / 540);
    m.line = m.font + m.font / 10;
    m.big_font = m.font + 10;
    m.big_line = m.big_font + m.big_font / 10;
    m.scale = static_cast<double>(screen_height) / 1080.0;
    m.margin = m.px(16);
    m.gap = m.px(16);
    m.padding = m.px(10);
    return m;
}

bool layers_exclusive(Layer a, Layer b) {
    const auto top_panel = [](Layer l) {
        return l == Layer::Debug || l == Layer::Perf || l == Layer::Graphs || l == Layer::Tablet ||
               l == Layer::DialsLeft || l == Layer::DialsRight;
    };
    return (a == Layer::Help && top_panel(b)) || (b == Layer::Help && top_panel(a));
}

bool layers_overdraw(Layer a, Layer b) {
    return (a == Layer::Help && b == Layer::ActionRing) ||
           (b == Layer::Help && a == Layer::ActionRing) ||
           (a == Layer::Tablet && b == Layer::Perf) || (b == Layer::Tablet && a == Layer::Perf) ||
           (a == Layer::DialsRight && b == Layer::Perf) ||
           (b == Layer::DialsRight && a == Layer::Perf) ||
           // El aviso del perfil se dibuja encima de todo, unos segundos, con su propio fondo.
           ((a == Layer::Profile) != (b == Layer::Profile));
}

bool layer_copilot_only(Layer layer) {
    return layer == Layer::Tablet || layer == Layer::DialsLeft || layer == Layer::DialsRight;
}

bool layers_may_overlap(Layer a, Layer b) {
    return layers_exclusive(a, b) || layers_overdraw(a, b);
}

std::string_view layer_name(Layer layer) {
    switch (layer) {
    case Layer::Indicator:
        return "indicador";
    case Layer::HelpHint:
        return "aviso de la ayuda";
    case Layer::Messages:
        return "mensajes";
    case Layer::Help:
        return "ayuda";
    case Layer::Debug:
        return "depuración";
    case Layer::Perf:
        return "rendimiento";
    case Layer::Graphs:
        return "gráficas";
    case Layer::ActionRing:
        return "anillo de la acción";
    case Layer::Tablet:
        return "tablet";
    case Layer::DialsLeft:
        return "diales de la izquierda";
    case Layer::DialsRight:
        return "diales de la derecha";
    case Layer::Profile:
        return "aviso del perfil";
    case Layer::Count:
        break;
    }
    return "";
}

std::string graph_panel_title(const GraphPanel& panel) {
    std::string title = panel.title;
    if (panel.unit[0] != '\0') {
        title += " (";
        title += panel.unit;
        title += ')';
    }
    return title;
}

std::string graph_channel_sample(const GraphPanel& panel, const GraphChannel& channel) {
    // Como telemetry_graphs.cpp: "%s %.2f" con varios canales y "%.1f" con uno.
    if (panel.channels.size() > 1) {
        return std::string(channel.name) + " -888.88";
    }
    return "-888.8";
}

GraphHeader graph_header(const GraphPanel& panel, const UiMetrics& m, int width) {
    GraphHeader header;
    const int gap = m.font * 3 / 5;
    header.items[0] = {0, 0};
    header.count = 1;
    int x = text_width(graph_panel_title(panel), m.font) + gap;
    int line = 0;
    for (const GraphChannel& channel : panel.channels) {
        if (header.count == kMaxGraphHeaderItems) {
            break;
        }
        const int slot = text_width(graph_channel_sample(panel, channel), m.font);
        if (x + slot > width && x > 0) {
            ++line;
            x = 0;
        }
        header.items[static_cast<std::size_t>(header.count++)] = {x, line};
        x += slot + gap;
    }
    header.lines = line + 1;
    return header;
}

int graph_panel_height(const GraphPanel& panel, const UiMetrics& m, const GraphGeometry& g) {
    return graph_header(panel, m, g.plot_width).lines * m.line + g.plot_height + g.panel_gap;
}

int graph_page_height(const GraphPage& page, const UiMetrics& m, const GraphGeometry& g) {
    int height = g.page_title_height;
    for (const GraphPanel& panel : page.panels) {
        height += graph_panel_height(panel, m, g);
    }
    return page.panels.empty() ? 0 : height - g.panel_gap;
}

int axis_bar_width(const UiMetrics& m) { return 10 * m.font; }
int axis_bars_width(const UiMetrics& m) { return 3 * axis_bar_width(m) + 2 * m.font; }

std::string debug_title(int page, int pages) {
    if (pages <= 1) {
        return "DEPURACIÓN (F3)";
    }
    return "DEPURACIÓN (F3 " + std::to_string(page + 1) + "/" + std::to_string(pages) + ")";
}

int debug_min_content_width(const ScreenLayout& layout) {
    const int wanted =
        text_width(std::string(static_cast<std::size_t>(kDebugMinChars), '8'), layout.m.font);
    // En una ventana más pequeña que las de diseño (el copiloto a 640x360) no cabe: el área manda.
    return std::min(wanted, layout.rect(Layer::Debug).w - 2 * layout.m.padding);
}

int debug_text_width(std::string_view text, int font_size) {
    std::string measured(text);
    for (char& c : measured) {
        if (c >= '0' && c <= '9') {
            c = '8';
        } else if (c == '-') {
            c = '+'; // el signo más ancho: un par que cambia de signo no mueve el panel
        }
    }
    return text_width(measured, font_size);
}

DebugPlan plan_debug(std::span<const DebugBlock> blocks, const ScreenLayout& layout) {
    DebugPlan plan;
    const UiRect& area = layout.rect(Layer::Debug);
    plan.capacity = std::max(2, (area.h - 2 * layout.m.padding) / layout.m.line);
    const int body = plan.capacity - 1; // sin el título
    int used = 0;
    int widest = 0;
    DebugPage page;
    const auto close = [&] {
        page.lines = used + 1;
        page.width = widest;
        plan.pages.push_back(page);
        page = DebugPage{};
        page.first_block = 0;
        used = 0;
        widest = 0;
    };
    for (std::size_t i = 0; i < blocks.size(); ++i) {
        const int lines = std::min(blocks[i].lines, body);
        if (page.block_count > 0 && used + lines > body) {
            close();
        }
        if (page.block_count == 0) {
            page.first_block = static_cast<int>(i);
        }
        ++page.block_count;
        used += lines;
        widest = std::max(widest, blocks[i].width);
    }
    close();
    const int pages = static_cast<int>(plan.pages.size());
    for (int i = 0; i < pages; ++i) {
        DebugPage& p = plan.pages[static_cast<std::size_t>(i)];
        p.width = std::max({p.width, text_width(debug_title(i, pages), layout.m.font),
                            debug_min_content_width(layout)});
    }
    return plan;
}

UiRect debug_panel_rect(const ScreenLayout& layout, int lines, int content_width) {
    const UiRect& area = layout.rect(Layer::Debug);
    UiRect r = area;
    r.w = std::min(area.w, content_width + 2 * layout.m.padding);
    r.h = std::min(area.h, lines * layout.m.line + 2 * layout.m.padding);
    return r;
}

int WidthHold::update(int wanted, double now_s) {
    if (wanted > held_ || (wanted < held_ && now_s - changed_s_ >= 1.0)) {
        held_ = wanted;
        changed_s_ = now_s;
    }
    return held_;
}

std::string help_title(int page, int pages) {
    return "Ayuda " + std::to_string(page + 1) + "/" + std::to_string(pages) +
           (page + 1 < pages ? " · H: página siguiente" : " · H: ocultar");
}

HelpGrid help_grid(std::span<const KeyBinding> table, const UiMetrics& m, int max_rows,
                   int max_width) {
    HelpGrid grid;
    grid.column_gap = m.font * 3 / 2;
    int text_width_max = 0;
    for (const KeyBinding& b : table) {
        // El ancho cabe en las tres familias: la ayuda no cambia de sitio al cambiar de mando.
        for (int f = 0; f < kPadFamilyCount; ++f) {
            grid.key_width =
                std::max(grid.key_width,
                         text_width(binding_label_short(b, static_cast<PadFamily>(f)), m.font));
        }
        text_width_max = std::max(text_width_max, text_width(b.text, m.font));
    }
    grid.text_x = grid.key_width + help_text_gap(m);
    for (int block = 0; block < kKeyBlockCount; ++block) {
        text_width_max = std::max(text_width_max,
                                  text_width(key_block_name(static_cast<KeyBlock>(block)), m.font) -
                                      grid.text_x);
    }
    grid.column_width = grid.text_x + text_width_max;
    // La fila 0 es el título.
    if (max_rows < 3) {
        return grid;
    }
    // Una sección (encabezado y entradas) se mueve entera a la columna siguiente si no cabe en lo
    // que queda de la actual y cabe entera en una columna; solo se parte si es más alta que una
    // columna, y entonces cada columna que la continúa repite su encabezado.
    const int capacity = max_rows - 1; // filas por columna, sin la del título
    int column = 0;
    int row = 1;
    for (int block = 0; block < kKeyBlockCount; ++block) {
        int count = 0;
        for (const KeyBinding& b : table) {
            count += static_cast<int>(b.block) == block ? 1 : 0;
        }
        if (count == 0) {
            continue;
        }
        const bool fits_whole = count + 1 <= capacity;
        if (row > 1 && (fits_whole ? row + count + 1 > max_rows : row + 2 > max_rows)) {
            ++column;
            row = 1;
        }
        const KeyBlock kind = static_cast<KeyBlock>(block);
        grid.cells.push_back({0, column, row++, kind, -1});
        for (std::size_t i = 0; i < table.size(); ++i) {
            const KeyBinding& b = table[i];
            if (static_cast<int>(b.block) != block) {
                continue;
            }
            if (row >= max_rows) {
                ++column;
                row = 1;
                grid.cells.push_back({0, column, row++, kind, -1});
            }
            grid.cells.push_back({0, column, row++, kind, static_cast<int>(i)});
            grid.rows = std::max(grid.rows, row);
        }
    }
    if (grid.cells.empty()) {
        return grid;
    }
    // Páginas: las columnas que caben a lo ancho (al menos una).
    const int per_page =
        std::max(1, (max_width + grid.column_gap) / (grid.column_width + grid.column_gap));
    const int total = column + 1;
    grid.pages = (total + per_page - 1) / per_page;
    grid.columns = std::min(total, per_page);
    for (HelpCell& cell : grid.cells) {
        cell.page = cell.column / per_page;
        cell.column %= per_page;
    }
    return grid;
}

std::span<const KeyBinding> help_table(ScreenKind kind) {
    if (kind == ScreenKind::Copilot) {
        return copilot_help_table();
    }
    // La del juego: sin las teclas que valen solo en otra ventana (Z, del copiloto).
    static const std::vector<KeyBinding> rows = [] {
        std::vector<KeyBinding> game;
        for (const KeyBinding& b : key_table()) {
            if ((b.contexts & kContextAll) != 0) {
                game.push_back(b);
            }
        }
        return game;
    }();
    return rows;
}

ScreenLayout layout_screen(int width, int height, ScreenKind kind) {
    const bool copilot = kind == ScreenKind::Copilot;
    ScreenLayout layout;
    layout.kind = kind;
    layout.width = width;
    layout.height = height;
    layout.m = ui_metrics(height);
    const UiMetrics& m = layout.m;
    layout.perf = perf_geometry(m);
    layout.graphs = graph_geometry(m);
    auto& r = layout.rects;
    const auto at = [&r](Layer layer) -> UiRect& { return r[static_cast<std::size_t>(layer)]; };

    // Arriba, de derecha a izquierda: F1, T y el panel de depuración con el resto del ancho.
    UiRect& perf = at(Layer::Perf);
    perf.w = perf_content_width(layout.perf, m) + 2 * m.padding;
    perf.h = perf_content_height(layout.perf) + 2 * m.padding;
    perf.x = width - m.margin - perf.w;
    perf.y = m.margin;

    UiRect& graphs = at(Layer::Graphs);
    if (!copilot) {
        graphs.w = layout.graphs.plot_width + 2 * m.padding;
        graphs.h = graphs_content_height(m, layout.graphs) + 2 * m.padding;
        graphs.x = perf.x - m.gap - graphs.w;
        graphs.y = m.margin;
    }

    // El área máxima de F3 (su alto se cierra al final, cuando se sabe dónde están los mensajes y
    // el anillo).
    UiRect& debug = at(Layer::Debug);
    debug.x = m.margin;
    debug.y = m.margin;
    debug.w = (copilot ? perf.x : graphs.x) - m.gap - debug.x;

    // Abajo: el indicador a la izquierda y el aviso de la ayuda a la derecha; encima, los
    // mensajes. En el copiloto, el indicador es una línea de texto normal que ocupa hasta el aviso.
    UiRect& indicator = at(Layer::Indicator);
    indicator.w = copilot ? samples_width(kCopilotIndicatorSamples, m.font)
                          : samples_width(kIndicatorSamples, m.big_font);
    indicator.h = copilot ? m.line : m.big_line;
    indicator.x = m.margin;
    indicator.y = height - m.margin - indicator.h;

    UiRect& hint = at(Layer::HelpHint);
    hint.w = samples_width(kHelpHintSamples, m.font);
    hint.h = m.line;
    hint.x = width - m.margin - hint.w;
    hint.y = indicator.bottom() - hint.h;
    if (copilot) {
        indicator.w = hint.x - m.gap - indicator.x;
    }

    UiRect& messages = at(Layer::Messages);
    messages.x = m.margin;
    messages.w = width - 2 * m.margin;
    messages.h = kMessageLines * m.line;
    messages.y = indicator.y - m.gap / 2 - messages.h;

    // El aviso del perfil de prueba, sobre los mensajes (solo en la pantalla del juego).
    if (!copilot) {
        UiRect& profile = at(Layer::Profile);
        profile.x = m.margin;
        profile.w = width - 2 * m.margin;
        profile.h = kProfileBannerLines * m.big_line + 2 * m.padding;
        profile.y = std::max(0, messages.y - m.gap / 2 - profile.h);
    }

    // La ayuda, en tantas columnas como pida su alto, desde arriba hasta los mensajes: mientras
    // se ve, no se dibujan la depuración, el rendimiento ni las gráficas (layers_exclusive).
    UiRect& help = at(Layer::Help);
    help.x = m.margin;
    help.y = m.margin;
    help.w = width - 2 * m.margin;
    help.h = messages.y - m.gap / 2 - help.y;
    layout.help =
        help_grid(help_table(kind), m, (help.h - 2 * m.padding) / m.line, help.w - 2 * m.padding);
    int debug_bottom = messages.y - m.gap / 2;
    if (copilot) {
        // La tablet, como si la llevara en las rodillas: centrada, del 60 % del ancho y el 55 % del
        // alto, con su borde de abajo sobre los mensajes. F3 acaba encima de ella (si no caben
        // sus líneas, pagina).
        UiRect& tablet = at(Layer::Tablet);
        tablet.w = width * 60 / 100;
        tablet.h = height * 55 / 100;
        tablet.x = (width - tablet.w) / 2;
        tablet.y = debug_bottom - tablet.h;
        // Los diales, en las columnas de los lados de la tablet, de su alto.
        UiRect& left = at(Layer::DialsLeft);
        left.x = m.margin;
        left.y = tablet.y;
        left.w = tablet.x - m.gap - left.x;
        left.h = tablet.h;
        UiRect& right = at(Layer::DialsRight);
        right.x = tablet.right() + m.gap;
        right.y = tablet.y;
        right.w = width - m.margin - right.x;
        right.h = tablet.h;
        debug_bottom = std::min(debug_bottom, tablet.y - m.gap);
        debug.h = debug_bottom - debug.y; // sin anillo de acciones
        return layout;
    }

    // El anillo, centrado, con su centro al 62 % del alto: la línea de debajo y el anillo caben
    // sobre los mensajes y bajo los paneles de arriba (lo comprueban los tests de este archivo).
    RingGeometry& ring = layout.ring;
    ring.diameter = std::max(8, height * 11 / 100);
    ring.thickness = std::max(2, ring.diameter / 8);
    ring.label_y = ring.diameter + m.px(6);
    UiRect& ring_rect = at(Layer::ActionRing);
    ring_rect.w = std::max(ring.diameter, samples_width(kRingSamples, m.font));
    ring_rect.h = ring.label_y + m.line;
    ring_rect.x = (width - ring_rect.w) / 2;
    ring_rect.y = height * 62 / 100 - ring.diameter / 2;
    // F3 llega hasta los mensajes y, si el anillo cae bajo su ancho, hasta encima del anillo.
    const bool ring_below = ring_rect.x < debug.right() && debug.x < ring_rect.right();
    debug.h = (ring_below ? std::min(debug_bottom, ring_rect.y - m.gap) : debug_bottom) - debug.y;
    return layout;
}

std::span<const std::string_view> layer_samples(Layer layer, ScreenKind kind) {
    const bool copilot = kind == ScreenKind::Copilot;
    switch (layer) {
    case Layer::Indicator:
        return copilot ? std::span<const std::string_view>(kCopilotIndicatorSamples)
                       : std::span<const std::string_view>(kIndicatorSamples);
    case Layer::HelpHint:
        return kHelpHintSamples;
    case Layer::Debug:
        return copilot ? std::span<const std::string_view>(kCopilotDebugSamples)
                       : std::span<const std::string_view>(kDebugSamples);
    case Layer::Perf:
        return kPerfSamples;
    case Layer::ActionRing:
        return kRingSamples;
    case Layer::Messages:
    case Layer::Help:
    case Layer::Graphs:
    case Layer::Tablet:
    case Layer::DialsLeft:
    case Layer::DialsRight:
    case Layer::Profile:
    case Layer::Count:
        break;
    }
    return {};
}

int layer_content_width(Layer layer, const ScreenLayout& layout) {
    const UiMetrics& m = layout.m;
    const bool copilot = layout.kind == ScreenKind::Copilot;
    if (copilot && (layer == Layer::Graphs || layer == Layer::ActionRing)) {
        return 0; // no existen en esta pantalla
    }
    if (layer == Layer::Tablet || layer == Layer::DialsLeft || layer == Layer::DialsRight) {
        return 0; // sin texto de peor caso: dibuja en su rectángulo (platform/tablet_geometry)
    }
    switch (layer) {
    case Layer::Indicator:
        return copilot ? samples_width(kCopilotIndicatorSamples, m.font)
                       : samples_width(kIndicatorSamples, m.big_font);
    case Layer::HelpHint:
        return samples_width(kHelpHintSamples, m.font);
    case Layer::Debug:
        return std::max(debug_min_content_width(layout),
                        copilot
                            ? samples_width(kCopilotDebugSamples, m.font)
                            : std::max(samples_width(kDebugSamples, m.font), axis_bars_width(m)));
    case Layer::Perf:
        return perf_content_width(layout.perf, m);
    case Layer::ActionRing:
        return std::max(layout.ring.diameter, samples_width(kRingSamples, m.font));
    case Layer::Help:
        return layout.help.columns * layout.help.column_width +
               std::max(0, layout.help.columns - 1) * layout.help.column_gap;
    case Layer::Graphs: {
        int width = layout.graphs.plot_width;
        for (const GraphPage& page : default_graph_pages()) {
            width = std::max(
                width, text_width(std::string("gráficas 8 · ") + page.title + "   (T: siguiente)",
                                  m.font));
        }
        return width;
    }
    case Layer::Messages:
    case Layer::Tablet:
    case Layer::DialsLeft:
    case Layer::DialsRight:
    case Layer::Profile:
    case Layer::Count:
        break;
    }
    return 0;
}

} // namespace rally::platform
