// Tarea notas-tablet (lote 11): mantener borrar con el mando (N1) y el panel que nunca enseña una
// nota pasada (N2), con la secuencia real de la prueba del 2026-12-16. Sin ventana ni mando.

#include "game/notes.h"
#include "platform/copilot_dial_input.h"
#include "platform/copilot_dials.h"
#include "platform/copilot_keys.h"
#include "platform/input_shaping.h"
#include "platform/keys.h"
#include "platform/note_panel.h"
#include "platform/notes_host.h"
#include "platform/pad_controls.h"

#include <doctest/doctest.h>

#include <array>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

using namespace rally;
using namespace rally::platform;
using game::NoteGrade;
using game::NoteMark;
using game::NoteSide;

namespace {

// --- N2: la secuencia de `20261216-113201-notas.csv` (carpeta de grabaciones de la copia
// principal), filas de los pasos 9505 a 24246, vaciar (23526) incluido. Cada fila: el paso, la
// orden que salió de lo que cantó el copiloto y la `s` del coche en ese paso. No se compara la
// columna de resultado (22979 salió `ok` y con notas-juego da «ya pasada»). En 20019, 20319 y 22979
// el texto no dice qué marca era: se usa «se abre»; ninguna cambia un ancla ni lo que mide N2.

struct Row {
    std::uint64_t step;
    game::NoteOrder order;
    double car_s;
};

game::NoteOrder corner(double s, NoteGrade g, NoteSide side) {
    return game::corner_order(s, g, side);
}
game::NoteOrder mark(NoteMark m) { return game::mark_order(m); }
game::NoteOrder distance50() { return game::distance_order(game::counter_distance(50)); }

std::vector<Row> real_rows() {
    return {
        {9505, corner(242.356, NoteGrade::G3, NoteSide::Left), 197.769},
        {9748, corner(382.887, NoteGrade::G3, NoteSide::Left), 205.818},
        {15899, mark(NoteMark::Opens), 603.305},
        {17102, distance50(), 758.030},
        {17498, mark(NoteMark::Opens), 805.333},
        {17522, mark(NoteMark::Opens), 807.968},
        {18008, mark(NoteMark::Long), 855.319},
        {18672, corner(995.483, NoteGrade::G2, NoteSide::Left), 919.348},
        {18924, mark(NoteMark::Long), 940.208},
        {19272, mark(NoteMark::Opens), 968.965},
        {20019, mark(NoteMark::Opens), 1025.269},
        {20319, mark(NoteMark::Opens), 1051.567},
        {20583, corner(1140.990, NoteGrade::G4, NoteSide::Right), 1071.821},
        {21815, mark(NoteMark::Long), 1143.005},
        {21935, distance50(), 1150.787},
        {21975, game::erase_last_order(), 1152.927},
        {22979, mark(NoteMark::Opens), 1186.672},
        {23098, corner(1263.255, NoteGrade::G4, NoteSide::Right), 1190.707},
        {23526, game::clear_all_order(), 1196.996},
        {24246, corner(1263.255, NoteGrade::G3, NoteSide::Left), 1195.913},
    };
}

constexpr std::int64_t ns_of_step(double step) {
    return static_cast<std::int64_t>(step / 240.0 * 1.0e9);
}

// Un hueco vivo con el ancla por detrás del coche es el fallo.
bool behind(const PanelSlot& slot, double car_s) {
    return slot.kind != PanelSlotKind::Empty && !slot.struck && slot.note.s < car_s;
}

} // namespace

TEST_CASE("notas-tablet N2: the panel never shows a live note behind the car (real 2026-12-16)") {
    const std::vector<Row> rows = real_rows();
    game::NoteQueue queue;
    queue.reset(2500.0);
    NotePanel panel;
    int frames = 0;
    int live_frames = 0;
    // Hasta la primera fila y entre filas: la `s` y el paso se interpolan en 10 puntos.
    double prev_s = 0.0;
    double prev_step = 0.0;
    for (const Row& row : rows) {
        for (int k = 1; k <= 10; ++k) {
            const double f = k / 10.0;
            const double s = prev_s + (row.car_s - prev_s) * f;
            const double step = prev_step + (static_cast<double>(row.step) - prev_step) * f;
            if (k == 10) {
                queue.apply(row.order, row.car_s);
            }
            panel.update(queue, s, ns_of_step(step));
            const PanelView& v = panel.view();
            CHECK_FALSE(behind(v.left, s));
            CHECK_FALSE(behind(v.right, s));
            ++frames;
            live_frames += v.left.kind != PanelSlotKind::Empty ? 1 : 0;
        }
        prev_s = row.car_s;
        prev_step = static_cast<double>(row.step);
    }
    CHECK(frames == 200);
    CHECK(live_frames > 0); // la secuencia sí enseñó notas
}

TEST_CASE("notas-tablet N2: at step 23098 note 5 (4 derecha, 1263) takes the first slot") {
    const std::vector<Row> rows = real_rows();
    game::NoteQueue queue;
    queue.reset(2500.0);
    NotePanel panel;
    for (const Row& row : rows) {
        if (row.step > 23098) {
            break;
        }
        queue.apply(row.order, row.car_s);
        panel.update(queue, row.car_s, ns_of_step(static_cast<double>(row.step)));
    }
    const PanelView& v = panel.view();
    REQUIRE(v.left.kind == PanelSlotKind::Corner);
    CHECK_FALSE(v.left.struck);
    CHECK(v.left.note.id == 5);
    CHECK(game::note_text(v.left.note) == "4 derecha");
    CHECK(v.left.note.s == doctest::Approx(1263.255));
    CHECK(v.right.kind == PanelSlotKind::Empty);
}

// --- N1: el gesto de borrar con el mando, del PadReading crudo a las órdenes.

namespace {

constexpr std::array<double, 4> kDts = {1.0 / 120.0, 1.0 / 60.0, 1.0 / 30.0, 0.1};

// La cadena de la ventana del copiloto con un mando: lectura cruda, seguimiento del mando activo,
// vista del copiloto por la tabla, mapeo de los diales y su lógica.
struct PadChain {
    PadTracker tracker;
    PadDialMapper mapper;
    CopilotDials dials;
    std::uint32_t erase_mask = pad_buttons(pad_for(action(CopilotAction::Erase)));

    // Un fotograma de `dt` con el botón de borrar `down`.
    DialsOutput frame(bool down, double dt, const CursorNote& cursor = {}) {
        PadReading reading;
        reading.id = 1;
        reading.buttons = (down ? erase_mask : 0u);
        const PadState raw = tracker.update(&reading, 1);
        const PadState pad = copilot_pad(raw);
        return dials.update(mapper.map(pad), dt, 123.0, true, false, cursor);
    }
    // El mando ya estaba activo (se usó antes): un botón sin relación con los diales.
    void warm_up() {
        PadReading reading;
        reading.id = 1;
        reading.buttons = 1u << kPadStart;
        tracker.update(&reading, 1);
        reading.buttons = 0;
        tracker.update(&reading, 1);
    }
};

struct Held {
    std::vector<game::NoteOrder> orders;
    int first_clear_frame = -1; // fotograma (desde 0) en que salió el vaciado
    int press_orders = 0;       // órdenes en el fotograma de pulsar
    double accumulated_at_clear = 0.0;
    int frames = 0;
};

// Mantiene `seconds` con el `dt` variable y suelta con un fotograma más. Recoge las órdenes.
Held hold_with_pad(PadChain& chain, double seconds, const CursorNote& cursor = {}) {
    Held out;
    double total = 0.0;
    double acc = 0.0; // lo acumulado por el botón: no cuenta el fotograma de pulsar
    int i = 0;
    while (total < seconds) {
        const double dt = kDts[static_cast<std::size_t>(i) % kDts.size()];
        const DialsOutput o = chain.frame(true, dt, cursor);
        if (i > 0) {
            acc += dt;
        }
        if (i == 0) {
            out.press_orders = o.count;
        }
        for (int k = 0; k < o.count; ++k) {
            out.orders.push_back(o.orders[static_cast<std::size_t>(k)]);
            if (o.orders[static_cast<std::size_t>(k)].kind == game::NoteOrderKind::ClearAll &&
                out.first_clear_frame < 0) {
                out.first_clear_frame = i;
                out.accumulated_at_clear = acc;
            }
        }
        total += dt;
        ++i;
    }
    out.frames = i;
    const DialsOutput released = chain.frame(false, kDts[1], cursor);
    for (int k = 0; k < released.count; ++k) {
        out.orders.push_back(released.orders[static_cast<std::size_t>(k)]);
    }
    return out;
}

} // namespace

TEST_CASE("notas-tablet N1: the erase bit comes from the key table, not a hand-written button") {
    PadChain chain;
    CHECK(chain.erase_mask == (1u << kPadWest));
    chain.warm_up();
    PadReading reading;
    reading.id = 1;
    reading.buttons = chain.erase_mask;
    const PadState pad = copilot_pad(chain.tracker.update(&reading, 1));
    CHECK(pad.active);
    CHECK(pad.face_west);
}

TEST_CASE("notas-tablet N1.1: holding erase 1.2 s with the pad gives one ClearAll and no press") {
    PadChain chain;
    chain.warm_up();
    const Held held = hold_with_pad(chain, 1.2);
    CHECK(held.press_orders == 0);
    REQUIRE(held.orders.size() == 1); // ni borrar antes ni nada al soltar
    CHECK(held.orders[0] == game::clear_all_order());
    // Sale en el primer fotograma en que lo acumulado llega a 1,0 s, no antes ni después.
    CHECK(held.first_clear_frame > 0);
    CHECK(held.accumulated_at_clear >= kEraseHoldS);
    CHECK(held.accumulated_at_clear -
              kDts[static_cast<std::size_t>(held.first_clear_frame) % kDts.size()] <
          kEraseHoldS);
}

TEST_CASE("notas-tablet N1.1: a 0.9 s hold with the pad gives one EraseLast on release") {
    {
        PadChain chain;
        chain.warm_up();
        const Held held = hold_with_pad(chain, 0.9);
        CHECK(held.press_orders == 0);
        REQUIRE(held.orders.size() == 1);
        CHECK(held.orders[0] == game::erase_last_order());
        CHECK(held.first_clear_frame < 0);
    }
    {
        // Con una nota en el cursor: borra esa.
        PadChain chain;
        chain.warm_up();
        const Held held = hold_with_pad(chain, 0.9, CursorNote{true, 321.5});
        REQUIRE(held.orders.size() == 1);
        CHECK(held.orders[0] == game::erase_this_order(321.5));
    }
}

TEST_CASE("notas-tablet N1.2: the erase button fills while held with the pad, like the mouse") {
    PadChain pad;
    pad.warm_up();
    CopilotDials mouse;
    DialsInput down;
    down.erase_down = true;
    double last = 0.0;
    for (int i = 0; i < 40; ++i) {
        const double dt = kDts[static_cast<std::size_t>(i) % kDts.size()];
        pad.frame(true, dt);
        mouse.update(down, dt, 123.0, true, false);
        const double p = pad.dials.view().erase_progress;
        CHECK(p == mouse.view().erase_progress);
        CHECK(p >= last);
        CHECK(p <= 1.0);
        if (i >= 1) {
            CHECK(p > 0.0);
        }
        last = p;
    }
    CHECK(last == 1.0);
    // El texto del botón: «borrar» mientras se llena, «vaciado» cuando la orden ya salió.
    CHECK(pad.dials.view().erase_cleared);
    CHECK(std::string(erase_button_label(pad.dials.view().erase_cleared)) == "vaciado");
    PadChain filling;
    filling.warm_up();
    for (int i = 0; i < 20; ++i) { // 0,33 s
        filling.frame(true, 1.0 / 60.0);
    }
    CHECK(filling.dials.view().erase_progress > 0.0);
    CHECK_FALSE(filling.dials.view().erase_cleared);
    CHECK(std::string(erase_button_label(filling.dials.view().erase_cleared)) == "borrar");
    filling.frame(false, 1.0 / 60.0);
    CHECK(filling.dials.view().erase_progress == 0.0);
    CHECK_FALSE(filling.dials.view().erase_cleared);
}

TEST_CASE("notas-tablet N1.3: after the clear the panel is empty, struck and the tone sounds") {
    game::NoteQueue queue;
    queue.reset(2500.0);
    queue.apply(corner(300.0, NoteGrade::G3, NoteSide::Left), 0.0);
    queue.apply(corner(500.0, NoteGrade::G4, NoteSide::Right), 0.0);
    NotePanel panel;
    panel.update(queue, 100.0, 0);
    REQUIRE(panel.view().left.kind == PanelSlotKind::Corner);
    REQUIRE(panel.view().right.kind == PanelSlotKind::Corner);
    const std::uint32_t before = panel.sounds().erase_beeps;
    queue.apply(game::clear_all_order(), 100.0);
    panel.update(queue, 100.0, kStrikeNs / 10);
    CHECK(panel.view().left.struck);
    CHECK(panel.view().right.struck);
    CHECK(panel.sounds().erase_beeps == before + 1);
    panel.update(queue, 100.0, 2 * kStrikeNs);
    CHECK(panel.view().left.kind == PanelSlotKind::Empty);
    CHECK(panel.view().right.kind == PanelSlotKind::Empty);
}

TEST_CASE("notas-tablet N1: the registry keeps one vaciar,ok and no borrar before it") {
    const std::filesystem::path dir =
        std::filesystem::temp_directory_path() / "rally_notas_tablet_n1_registro";
    {
        std::error_code ignored;
        std::filesystem::remove_all(dir, ignored);
    }
    const std::string log_path = (dir / "pasada-notas.csv").string();
    NotesSession session;
    session.start_stage(2000.0, {{100.0, 150.0, 0.5}, {300.0, 350.0, -0.5}}, "prueba", log_path);
    std::uint64_t step = 1000;
    session.apply_person_order(corner(100.0, NoteGrade::G3, NoteSide::Left), step++, 10.0);
    session.apply_person_order(corner(300.0, NoteGrade::G4, NoteSide::Right), step++, 20.0);
    session.apply_person_order(corner(500.0, NoteGrade::G2, NoteSide::Left), step++, 30.0);
    REQUIRE(session.queue().size() == 3);

    PadChain chain;
    chain.warm_up();
    const Held held = hold_with_pad(chain, 1.2);
    for (const game::NoteOrder& order : held.orders) {
        session.apply_person_order(order, step++, 40.0);
    }
    CHECK(session.queue().size() == 0);
    session.close();

    std::vector<std::string> lines;
    {
        std::ifstream file(log_path, std::ios::binary);
        std::string line;
        while (std::getline(file, line)) {
            lines.push_back(line);
        }
    }
    int clears = 0;
    int erases = 0;
    std::string clear_line;
    for (const std::string& line : lines) {
        if (line.find(",vaciar,ok,") != std::string::npos) {
            ++clears;
            clear_line = line;
        }
        if (line.find(",borrar,") != std::string::npos) {
            ++erases;
        }
    }
    CHECK(clears == 1);
    CHECK(erases == 0);
    // Columna `erased` (la 11.ª): todas las notas que había.
    std::vector<std::string> fields;
    {
        std::stringstream s(clear_line);
        std::string f;
        while (std::getline(s, f, ',')) {
            fields.push_back(f);
        }
    }
    REQUIRE(fields.size() > 10);
    CHECK(fields[10] == "3");
    std::error_code ignored;
    std::filesystem::remove_all(dir, ignored);
}

TEST_CASE("notas-tablet N1: the erase button text follows the view, never the first press") {
    DialsView view;
    for (const double progress : {0.1, 0.5, 0.9}) {
        view.erase_progress = progress;
        view.erase_cleared = false;
        CHECK(std::string(erase_button_text(view).text) == "borrar");
        CHECK_FALSE(erase_button_text(view).highlight);
    }
    view.erase_progress = 1.0;
    view.erase_cleared = true;
    CHECK(std::string(erase_button_text(view).text) == "vaciado");
    CHECK(erase_button_text(view).highlight);
    view.erase_progress = 0.0;
    view.erase_cleared = false;
    CHECK(std::string(erase_button_text(view).text) == "borrar");
}

TEST_CASE("notas-tablet N1: the drawing takes the erase text from erase_button_text") {
    // dials_draw usa raylib y no corre sin ventana: se guarda lo que importa del texto fuente. Si
    // vuelve a decidir el texto por su cuenta («vaciando...» desde el progreso), este test falla.
    std::ifstream file(RALLY_SOURCE_DIR "/src/platform/dials_draw.cpp", std::ios::binary);
    REQUIRE(file.good());
    std::ostringstream text;
    text << file.rdbuf();
    const std::string src = text.str();
    CHECK(src.find("erase_button_text(view)") != std::string::npos);
    CHECK(src.find("vaciando") == std::string::npos);
    CHECK(src.find("\"borrar\"") == std::string::npos);
}

TEST_CASE("notas-tablet N1: dials_draw.cpp has no double-encoded UTF-8 (mojibake)") {
    // Guardia de un fallo real del lote 11: reescribir el archivo con otra codificación dejó
    // «última» como C3 83 C2 BA, y la tablet habría mostrado el texto roto. Un carácter UTF-8 leído
    // como Latin-1 y vuelto a guardar empieza por C3 83 o C3 82 seguido de un byte C2 xx.
    std::ifstream file(RALLY_SOURCE_DIR "/src/platform/dials_draw.cpp", std::ios::binary);
    REQUIRE(file.good());
    std::ostringstream text;
    text << file.rdbuf();
    const std::string src = text.str();
    int doubled = 0;
    for (std::size_t i = 0; i + 3 < src.size(); ++i) {
        const auto b = [&](std::size_t k) { return static_cast<unsigned char>(src[i + k]); };
        if (b(0) == 0xC3 && (b(1) == 0x83 || b(1) == 0x82) && b(2) == 0xC2 && b(3) >= 0x80 &&
            b(3) <= 0xBF) {
            ++doubled;
        }
    }
    CHECK(doubled == 0);
    // Y lo que debe seguir bien: la tablet dice «última» con sus bytes de siempre.
    CHECK(src.find("\"ú" "ltima: \"") != std::string::npos);
}
