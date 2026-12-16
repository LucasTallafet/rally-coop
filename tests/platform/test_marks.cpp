// Tarea marca (lote 11): la marca del conductor (Intro / botón Este). Sin ventana: la fila, la
// escritura, el gesto por el camino de lectura de verdad (tabla de teclas, pad_pressed y el
// guardián) y el nombre del archivo hermano de la grabación.

#include "car_worlds.h"
#include "platform/demo_world_keys.h"
#include "platform/keys.h"
#include "platform/marks.h"
#include "platform/pad_controls.h"
#include "platform/stage_mode.h"
#include "platform/window_keys.h"
#include "sim/jolt_runtime.h"
#include "sim/sim_world.h"
#include "stage_driver.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

using namespace rally;
using namespace rally::platform;
namespace fs = std::filesystem;

namespace {

// Carpeta temporal propia, con el nombre del test; se vacía al empezar y al acabar.
struct TempDir {
    fs::path path;
    explicit TempDir(const std::string& name) : path(fs::temp_directory_path() / name) {
        std::error_code ec;
        fs::remove_all(path, ec);
        fs::create_directories(path);
    }
    ~TempDir() {
        std::error_code ec;
        fs::remove_all(path, ec);
    }
    std::string file(const std::string& name) const {
        const std::u8string u = (path / name).u8string();
        return std::string(u.begin(), u.end());
    }
};

std::string read_all(const std::string& path) {
    std::ifstream in(fs::path(std::u8string(path.begin(), path.end())), std::ios::binary);
    std::stringstream ss;
    ss << in.rdbuf();
    return ss.str();
}

std::vector<std::string> lines_of(const std::string& text) {
    std::vector<std::string> out;
    std::istringstream in(text);
    for (std::string line; std::getline(in, line);) {
        out.push_back(line);
    }
    return out;
}

MarkInput stage_input(std::uint64_t step) {
    MarkInput m;
    m.step = step;
    m.in_stage = true;
    m.s = 123.4567;
    m.t = -1.5;
    m.speed_mps = 30.0 / 3.6;
    return m;
}

} // namespace

TEST_CASE("marcas: the row, in the stage, in the zone, without profile and with a profile name") {
    CHECK(mark_csv_header() == "# format=1\npaso,s,t,kmh,perfil,numero\n");
    // Con tramo: s y t con 3 decimales, kmh con 1 y punto decimal; a 8,3333 m/s, 30,0 km/h.
    CHECK(mark_csv_row(stage_input(1200), 1) == "1200,123.457,-1.500,30.0,,1\n");
    // Sin tramo (zona y recinto): s y t vacíos.
    MarkInput zone;
    zone.step = 7;
    zone.speed_mps = 0.0;
    CHECK(mark_csv_row(zone, 3) == "7,,,0.0,,3\n");
    // Con perfil, y con uno con coma y comillas.
    MarkInput named = stage_input(2);
    named.profile = "turbo-normal";
    CHECK(mark_csv_row(named, 2) == "2,123.457,-1.500,30.0,turbo-normal,2\n");
    named.profile = "alabeo, \"nuevo\"";
    CHECK(mark_csv_row(named, 2) == "2,123.457,-1.500,30.0,\"alabeo, \"\"nuevo\"\"\",2\n");
}

TEST_CASE("marcas: two marks give two rows with one header; a new recording starts another file") {
    const TempDir dir("marcas_two_marks");
    MarkLog log;
    const std::string first = dir.file("a-marcas.csv");
    log.start(first);
    CHECK_FALSE(fs::exists(fs::path(first))); // start no crea nada
    int number = 0;
    std::string error;
    CHECK(log.add(stage_input(100), number, error) == MarkOutcome::Written);
    CHECK(number == 1);
    CHECK(log.add(stage_input(250), number, error) == MarkOutcome::Written);
    CHECK(number == 2);
    CHECK(log.count() == 2);
    const std::vector<std::string> rows = lines_of(read_all(first));
    REQUIRE(rows.size() == 4);
    CHECK(rows[0] == "# format=1");
    CHECK(rows[1] == "paso,s,t,kmh,perfil,numero");
    CHECK(rows[2] == "100,123.457,-1.500,30.0,,1");
    CHECK(rows[3] == "250,123.457,-1.500,30.0,,2");
    // Otra grabación: otro archivo y el contador en 1; el primero no cambia.
    const std::string second = dir.file("b-marcas.csv");
    log.start(second);
    CHECK(log.count() == 0);
    CHECK(log.add(stage_input(9), number, error) == MarkOutcome::Written);
    CHECK(number == 1);
    CHECK(lines_of(read_all(second)).size() == 3);
    CHECK(lines_of(read_all(first)).size() == 4);
}

TEST_CASE("marcas: no marks, no file; no steps, no mark; no path, no mark") {
    const TempDir dir("marcas_no_marks");
    MarkLog log;
    const std::string path = dir.file("c-marcas.csv");
    log.start(path);
    CHECK_FALSE(fs::exists(fs::path(path)));
    int number = 0;
    std::string error;
    // Paso 0 (justo tras reconstruir): la grabación no se escribirá, tampoco hay marca.
    CHECK(log.add(stage_input(0), number, error) == MarkOutcome::NoSteps);
    CHECK(log.count() == 0);
    CHECK_FALSE(fs::exists(fs::path(path)));
    // Sin ruta (--golden, sin grabación).
    MarkLog none;
    none.start("");
    CHECK(none.add(stage_input(5), number, error) == MarkOutcome::NoFile);
    CHECK(none.count() == 0);
}

TEST_CASE("marcas: a write failure leaves the counter where it was") {
    const TempDir dir("marcas_write_failure");
    // Un archivo `x`: no puede ser carpeta, así que x/y-marcas.csv no se puede crear.
    {
        std::ofstream blocker(dir.path / "x");
        blocker << "x";
    }
    MarkLog log;
    log.start(dir.file("x/y-marcas.csv"));
    int number = 0;
    std::string error;
    CHECK(log.add(stage_input(10), number, error) == MarkOutcome::Error);
    CHECK_FALSE(error.empty());
    CHECK(log.count() == 0);
    CHECK(number == 0);
}

TEST_CASE("marcas: the sibling name of a recording (notes and marks share it)") {
    CHECK(recording_sibling_name("20261216-101010.rrec", "-notas.csv") ==
          "20261216-101010-notas.csv");
    CHECK(recording_sibling_name("20261216-101010-2.rrec", "-marcas.csv") ==
          "20261216-101010-2-marcas.csv");
    CHECK(recording_sibling_name("", "-marcas.csv") == "partida-marcas.csv");
    CHECK(recording_sibling_name(".rrec", "-notas.csv") ==
          ".rrec-notas.csv"); // como antes: size() > 5
}

TEST_CASE("marcas: the key and the button, read the real way, in the four contexts") {
    const ActionRef mark = action(WorldAction::Mark);
    // Intro sin Alt; Alt+Intro sigue siendo F11 y no choca.
    const std::array<KeyChord, 2> chords = chords_for(mark);
    CHECK(chords[0].key == Key::Enter);
    CHECK_FALSE(chords[0].alt);
    bool alt_enter_is_window = false;
    for (const KeyBinding& b : key_table()) {
        for (const KeyChord& c : b.keys) {
            if (c.key == Key::Enter && c.alt && b.table == &kWindowKeys) {
                alt_enter_is_window = true;
            }
        }
    }
    CHECK(alt_enter_is_window);
    CHECK(count_key_conflicts(key_table()) == 0);
    // El mando: Este (B Xbox, Círculo PlayStation, A Switch Pro), por posición.
    CHECK(pad_for(mark) == PadControl::FaceEast);
    const std::uint32_t east = 1u << kPadEast;
    for (const std::uint8_t context : {kContextZone, kContextBlind, kContextArena, kContextStage}) {
        INFO("contexto ", static_cast<int>(context));
        CHECK(pad_pressed(mark, context, east));
        CHECK_FALSE(pad_pressed(mark, context, 1u << kPadWest));
        CHECK_FALSE(pad_pressed(mark, context, 0u));
        CHECK(action_valid_in(mark, context));
    }
    // En la ventana del copiloto ni la tecla ni el botón son de la marca.
    CHECK_FALSE(pad_pressed(mark, kContextCopilot, east));
    CHECK_FALSE(action_valid_in(mark, kContextCopilot));
    // No pide coche parado.
    CHECK_FALSE(action_needs_stop(mark));
}

TEST_CASE(
    "marcas: with the car moving at 30 km/h in the stage the key fires (the gate is closed)") {
    const sim::JoltRuntime runtime;
    StageSelection selection;
    std::string error;
    REQUIRE_MESSAGE(selection.set_text(tests::lazadas_stage_text(), error), error);
    sim::WorldDesc desc = stage_world_desc(selection, tests::reference_car(), {});
    desc.car_spawn.speed = 30.0f / 3.6f;
    sim::SimWorld world;
    world.build(desc);
    world.seal();
    world.set_telemetry(true);
    REQUIRE(world.stage_run() != nullptr);
    for (int i = 0; i < 20; ++i) {
        world.step(sim::SimInput{});
    }
    const KeyGate gate = make_key_gate(world, false);
    CHECK_FALSE(gate.allowed);
    CHECK(key_press_outcome(action(WorldAction::Mark), true, gate) == KeyPress::Fire);
    CHECK(key_press_outcome(action(WorldAction::Mark), false, gate) == KeyPress::Idle);
    // Y el estado que se apunta sale del último paso: paso, s, t y velocidad, de la simulación.
    MarkInput input;
    input.step = static_cast<std::uint64_t>(world.telemetry().step);
    input.in_stage = true;
    input.s = world.stage_run()->s;
    input.t = world.stage_run()->t;
    input.speed_mps = static_cast<double>(world.telemetry().speed);
    CHECK(input.step == 20);
    const std::vector<std::string> fields = lines_of(mark_csv_row(input, 1));
    REQUIRE(fields.size() == 1);
    CHECK(fields[0].rfind("20,", 0) == 0);
    // Medida (sin umbral): el coste de una marca, para el informe.
    const TempDir dir("marcas_cost");
    MarkLog log;
    log.start(dir.file("m-marcas.csv"));
    int number = 0;
    using Clock = std::chrono::steady_clock;
    double worst_us = 0.0;
    double total_us = 0.0;
    constexpr int kMarks = 50;
    for (int i = 0; i < kMarks; ++i) {
        const auto t0 = Clock::now();
        REQUIRE(log.add(input, number, error) == MarkOutcome::Written);
        const double us = std::chrono::duration<double, std::micro>(Clock::now() - t0).count();
        total_us += us;
        worst_us = std::max(worst_us, us);
    }
    MESSAGE("MarkLog::add: media ", total_us / kMarks, " us, peor ", worst_us, " us");
}
