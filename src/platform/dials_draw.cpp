#include "platform/dials_draw.h"

#include "platform/demo_common.h"
#include "platform/note_icons.h"
#include "platform/ui_text.h"

#include <raylib.h>

#include <algorithm>
#include <array>
#include <string>

namespace rally::platform {

using namespace demo;

namespace {

constexpr Color kPanel{20, 22, 26, 235};
constexpr Color kWheelBackground{30, 34, 40, 255};
constexpr Color kWheelRing{70, 76, 88, 255};
constexpr Color kSelected{255, 170, 40, 255}; // el color del cursor de la tablet
constexpr Color kButton{44, 49, 58, 255};

// Etiquetas cortas de las posiciones (caben en la rueda; la ayuda y la tabla de teclas tienen los
// nombres completos).
constexpr const char* kMainLabels[7] = {"6", "5", "4", "3", "2", "1", "H"};
constexpr const char* kSecondaryLabels[kSecondaryCount] = {"cierra", "abre", "larga"};
constexpr Color kInk{20, 16, 8, 255}; // la Â«!Â» del cuidado, sobre el cuerpo del icono
// El icono de un peligro en la rueda ocupa esta parte del radio (a 1280x720, unos 23 px).
constexpr float kIconRadius = 0.40f;

Vector2 vec(int x, int y) { return Vector2{static_cast<float>(x), static_cast<float>(y)}; }

// Texto con su centro en (cx, cy), sin salirse de la capa.
void centered(Overlay& overlay, Layer layer, int cx, int cy, const std::string& text, Color color,
              bool big = false) {
    const UiMetrics& m = overlay.metrics();
    const int font = big ? m.big_font : m.font;
    const int w = text_width(text, font);
    const UiRect& r = overlay.rect(layer);
    const int x = std::clamp(cx - w / 2, r.x + 1, std::max(r.x + 1, r.right() - w - 1));
    const int y = std::clamp(cy - font / 2, r.y + 1, std::max(r.y + 1, r.bottom() - font - 1));
    overlay.text(layer, x, y, text, color, big);
}

void button(Overlay& overlay, Layer layer, const UiRect& r, const std::string& text, Color fill,
            Color color) {
    DrawRectangle(r.x, r.y, r.w, r.h, fill);
    centered(overlay, layer, r.x + r.w / 2, r.y + r.h / 2, text, color);
}

// Un icono de platform/note_icons con su centro en (cx, cy) y lado `size` px. DrawTriangle pide el
// sentido que da un producto vectorial negativo en pÃ­xeles (y hacia abajo): se ordena aquÃ­, no se
// supone.
void icon(const game::NoteMark mark, int cx, int cy, float size, Color body) {
    const auto px = [&](const std::array<float, 2>& v) {
        return Vector2{static_cast<float>(cx) + v[0] * size, static_cast<float>(cy) - v[1] * size};
    };
    for (const IconTri& t : mark_icon_tris(mark)) {
        Vector2 a = px(t.a);
        Vector2 b = px(t.b);
        Vector2 c = px(t.c);
        if ((b.x - a.x) * (c.y - a.y) - (c.x - a.x) * (b.y - a.y) > 0.0f) {
            std::swap(b, c);
        }
        DrawTriangle(a, b, c, t.role == IconRole::Ink ? kInk : body);
    }
}

void wheel(Overlay& overlay, Layer layer, const DialCircle& c, const WheelSpec& spec,
           const char* const* labels, int count, int side, bool open, int selected,
           bool icons = false, int flash_index = -1, float flash_alpha = 0.0f) {
    const float unit = static_cast<float>(std::max(1.0, overlay.metrics().scale));
    DrawCircle(c.cx, c.cy, static_cast<float>(c.r), kWheelBackground);
    DrawRing(vec(c.cx, c.cy), static_cast<float>(c.r) - unit, static_cast<float>(c.r), 0.0f, 360.0f,
             48, kWheelRing);
    // La zona muerta del centro (de donde no se elige nada).
    DrawCircleLines(c.cx, c.cy, kWheelDeadzone * static_cast<float>(c.r), kWheelRing);
    for (int i = 0; i < count; ++i) {
        const bool chosen = open && i == selected;
        const DialPoint p = dial_item_point(c, spec, i, side, chosen ? 0.78f : 0.74f);
        if (i == flash_index) {
            // El destello de lo que se acaba de confirmar, detrÃ¡s de la etiqueta para que se lea.
            DrawCircle(p.x, p.y, 0.22f * static_cast<float>(c.r), Fade(kSelected, flash_alpha));
        }
        if (chosen) {
            DrawLineEx(vec(c.cx, c.cy), vec(p.x, p.y), 2.0f * unit, kSelected);
        }
        if (icons) {
            icon(hazard_mark(i), p.x, p.y,
                 (chosen ? 1.25f : 1.0f) * kIconRadius * static_cast<float>(c.r),
                 chosen ? kSelected : kText);
        } else {
            centered(overlay, layer, p.x, p.y, labels[i], chosen ? kSelected : kText, chosen);
        }
    }
}

} // namespace

void DialsDraw::draw(Overlay& overlay, const DialsGeometry& g, const DialsView& view,
                     const net::NotesState& notes, double car_s, double now_s, int cursor_note) {
    const std::int64_t t0 = now_ns();
    const UiMetrics& m = overlay.metrics();
    arrival_.observe(notes.generation, notes.revision,
                     notes.last_result == game::NoteResult::Applied, notes.count, now_s);
    const float arrival = static_cast<float>(arrival_.fraction(now_s));
    const float flash_alpha = 0.85f * static_cast<float>(view.flash_fraction);
    overlay.panel(Layer::DialsLeft, kPanel);
    overlay.panel(Layer::DialsRight, kPanel);

    // --- Izquierda: el dial principal.
    const bool main_open = view.open == DialKind::Main;
    const bool left = view.side == game::NoteSide::Left;
    centered(overlay, Layer::DialsLeft, g.side_label.x + g.side_label.w / 2,
             g.side_label.y + g.side_label.h / 2,
             main_open ? (left ? "IZQUIERDA" : "DERECHA") : "curvas", main_open ? kSelected : kDim,
             true);
    // Las dos medias ruedas: la del lado elegido, con su elecciÃ³n; la otra, en reposo.
    DrawCircle(g.main.cx, g.main.cy, static_cast<float>(g.main.r), kWheelBackground);
    DrawCircleLines(g.main.cx, g.main.cy, static_cast<float>(g.main.r), kWheelRing);
    DrawLine(g.main.cx, g.main.cy - g.main.r, g.main.cx, g.main.cy + g.main.r, kWheelRing);
    for (int side = -1; side <= 1; side += 2) {
        const bool this_side = main_open && ((side < 0) == left);
        for (int i = 0; i < kMainWheel.count; ++i) {
            const bool chosen = this_side && i == view.selected;
            const DialPoint p =
                dial_item_point(g.main, kMainWheel, i, side, chosen ? 0.80f : 0.70f);
            if (view.flash == DialKind::Main && i == view.flash_selected &&
                (side < 0) == (view.flash_side == game::NoteSide::Left)) {
                DrawCircle(p.x, p.y, 0.22f * static_cast<float>(g.main.r),
                           Fade(kSelected, flash_alpha));
            }
            if (chosen) {
                DrawLineEx(vec(g.main.cx, g.main.cy), vec(p.x, p.y),
                           2.0f * static_cast<float>(std::max(1.0, m.scale)), kSelected);
            }
            centered(overlay, Layer::DialsLeft, p.x, p.y, kMainLabels[i],
                     chosen ? kSelected : (main_open && !this_side ? kDim : kText), chosen);
        }
    }
    // El botÃ³n de borrar: se llena en proporciÃ³n al tiempo mantenido (hasta el vaciado).
    DrawRectangle(g.erase.x, g.erase.y, g.erase.w, g.erase.h, kButton);
    if (view.erase_progress > 0.0) {
        DrawRectangle(g.erase.x, g.erase.y, static_cast<int>(g.erase.w * view.erase_progress),
                      g.erase.h, Fade(kSelected, 0.55f));
    }
    const EraseButtonText erase_text = erase_button_text(view);
    centered(overlay, Layer::DialsLeft, g.erase.x + g.erase.w / 2, g.erase.y + g.erase.h / 2,
             erase_text.text, erase_text.highlight ? kSelected : kText, true);
    if (cursor_note >= 0 && cursor_note < notes.count) {
        overlay.text_fit(Layer::DialsLeft, g.cursor_note_line.x, g.cursor_note_line.y,
                         "cursor: " +
                             game::note_text(notes.notes[static_cast<std::size_t>(cursor_note)]),
                         kSelected);
    }
    // Lo que el host aplicÃ³: la Ãºltima nota y las que quedan por delante.
    std::string last = "Ãºltima: -";
    Color last_color = kDim;
    if (notes.last_result != game::NoteResult::Applied) {
        last = notes.last_result == game::NoteResult::NoNote ? "sin esa nota" : "ya pasada";
        last_color = kError;
    } else if (notes.has_last) {
        last = "Ãºltima: " + game::note_text(notes.last);
        last_color = kText;
    }
    if (arrival > 0.0f) {
        // La nota que acaba de entrar en la cola: la fila se enciende y se apaga.
        DrawRectangle(g.last_line.x - 2, g.last_line.y - 1, g.last_line.w + 4, m.font + 2,
                      Fade(kSelected, 0.55f * arrival));
    }
    overlay.text_fit(Layer::DialsLeft, g.last_line.x, g.last_line.y, last, last_color);
    overlay.text_fit(Layer::DialsLeft, g.pending_line.x, g.pending_line.y,
                     "pendientes: " + std::to_string(net::notes_ahead(notes, car_s)), kText);

    // --- Derecha: tres bloques iguales, el secundario, los peligros (con sus iconos) y el
    // contador de la distancia.
    overlay.text(Layer::DialsRight, g.secondary_title.x, g.secondary_title.y, "marcas", kDim);
    wheel(overlay, Layer::DialsRight, g.secondary, kSecondaryWheel, kSecondaryLabels,
          kSecondaryCount, 1, view.open == DialKind::Secondary, view.selected, false,
          view.flash == DialKind::Secondary ? view.flash_selected : -1, flash_alpha);
    overlay.text(Layer::DialsRight, g.hazard_title.x, g.hazard_title.y, "peligros", kDim);
    wheel(overlay, Layer::DialsRight, g.hazard, kRing8Wheel, nullptr, kHazardCount, 1,
          view.open == DialKind::Hazard, view.selected, true,
          view.flash == DialKind::Hazard ? view.flash_selected : -1, flash_alpha);
    overlay.text(Layer::DialsRight, g.distance_title.x, g.distance_title.y, "distancia", kDim);
    {
        const CounterGeometry& c = g.counter;
        const bool open = view.open == DialKind::Distance;
        DrawRectangle(c.display.x, c.display.y, c.display.w, c.display.h, kWheelBackground);
        centered(overlay, Layer::DialsRight, c.display.x + c.display.w / 2,
                 c.display.y + c.display.h / 2, distance_label(view.counter_m),
                 open ? kSelected : kText, true);
        if (view.flash == DialKind::Distance) {
            DrawRectangle(c.display.x, c.display.y, c.display.w, c.display.h,
                          Fade(kSelected, 0.6f * static_cast<float>(view.flash_fraction)));
        }
        button(overlay, Layer::DialsRight, c.minus, "-", kButton, kText);
        button(overlay, Layer::DialsRight, c.plus, "+", kButton, kText);
        button(overlay, Layer::DialsRight, c.sing, "cantar", kButton, kStrong);
    }
    draw_ns_ = now_ns() - t0;
}

} // namespace rally::platform
