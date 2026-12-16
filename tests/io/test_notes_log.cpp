// Registro de notas: una fila por orden, con la distancia real hasta el cambio de dirección
// siguiente, frente a lo calculado a mano en lazadas.

#include "game/direction_changes.h"
#include "game/notes.h"
#include "io/notes_log.h"
#include "sim/stage_axis.h"
#include "stage_driver.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

using namespace rally::game;
using namespace rally::io;

namespace {

std::vector<DirectionChange> lazadas_changes() {
    rally::sim::StageAxis axis;
    const rally::sim::StageParseResult r =
        rally::sim::StageAxis::parse(rally::tests::lazadas_stage_text(), axis);
    INFO(r.error);
    REQUIRE(r.ok);
    return direction_changes(axis);
}

std::string fixed3(double v) {
    char text[64];
    std::snprintf(text, sizeof(text), "%.3f", v);
    return text;
}

std::vector<std::string> lines_of(const std::string& text) {
    std::vector<std::string> out;
    std::size_t start = 0;
    while (start < text.size()) {
        const std::size_t end = text.find('\n', start);
        out.push_back(text.substr(start, end - start));
        if (end == std::string::npos) {
            break;
        }
        start = end + 1;
    }
    return out;
}

struct Step {
    std::uint64_t step;
    double car_s;
    NoteOrder order;
    std::string expected; // la fila entera
};

} // namespace

TEST_CASE("notes_log: the rows of a test run in lazadas") {
    const std::vector<DirectionChange> c = lazadas_changes();
    REQUIRE(c.size() == 6);
    const std::string a0 = fixed3(c[0].s_start);
    const std::string a1 = fixed3(c[1].s_start);
    const std::string a2 = fixed3(c[2].s_start);
    const std::string a5 = fixed3(c[5].s_start);
    // La primera orden es un modificador con la cola vacía: no hace nada y se registra.
    const std::vector<Step> steps = {
        {1, 0.0, mark_order(NoteMark::Tightens), "1,modificador,sin nota,,,,,,,0.000,0"},
        {10, 0.0, corner_order(c[0].s_start, NoteGrade::G4, NoteSide::Right),
         "10,curva,ok,1," + a0 + ",4 derecha,,,140.000,0.000,0"},
        {20, 12.5, distance_order(counter_distance(150)),
         "20,distancia,ok,1," + a0 + ",4 derecha,150,contador,140.000,12.500,0"},
        {30, 12.5, corner_order(c[1].s_start, NoteGrade::G2, NoteSide::Left),
         "30,curva,ok,2," + a1 + ",2 izquierda,,,0.000,12.500,0"},
        {40, 12.5, mark_order(NoteMark::Tightens),
         "40,modificador,ok,2," + a1 + ",2 izquierda se cierra,,,0.000,12.500,0"},
        {50, 12.5, distance_order(counter_distance(60)),
         "50,distancia,ok,2," + a1 + ",2 izquierda se cierra,60,contador,0.000,12.500,0"},
        {60, 12.5, corner_order(c[2].s_start, NoteGrade::G3, NoteSide::Right),
         "60,curva,ok,3," + a2 + ",3 derecha,,,80.000,12.500,0"},
        {70, 12.5, distance_order(counter_distance(0)),
         "70,distancia,ok,3," + a2 + ",3 derecha,y,contador,80.000,12.500,0"},
        {80, 12.5, hazard_order(300.0, NoteMark::Crest),
         "80,peligro,ok,4,300.000,cresta,,,140.000,12.500,0"},
        {90, 12.5, erase_last_order(), "90,borrar,ok,4,300.000,cresta,,,140.000,12.500,1"},
        // Vaciar quita todas, también las que el coche ya ha pasado (las tres están por detrás).
        {100, 500.0, clear_all_order(), "100,vaciar,ok,,,,,,,500.000,3"},
        {110, 500.0, corner_order(c[5].s_start, NoteGrade::Hairpin, NoteSide::Left),
         "110,curva,ok,5," + a5 + ",H izquierda,,,,500.000,0"},
        {120, 500.0, hazard_order(300.0, NoteMark::DontCut),
         "120,peligro,ok,6,300.000,no cortes,,,140.000,500.000,0"},
        // La nota de 300 m ya está pasada (coche en 500): «ya pasada», con la nota como está.
        {125, 500.0, mark_order(NoteMark::Bumps),
         "125,modificador,ya pasada,6,300.000,no cortes,,,140.000,500.000,0"},
        {130, 500.0, clear_all_order(), "130,vaciar,ok,,,,,,,500.000,2"},
        // Sin nada que vaciar, el resultado no es «ok».
        {140, 500.0, clear_all_order(), "140,vaciar,sin nota,,,,,,,500.000,0"},
    };

    const std::filesystem::path dir =
        std::filesystem::temp_directory_path() / "rally_notes_log_test";
    std::filesystem::remove_all(dir);
    const std::string path = (dir / "sub" / "notas.csv").string(); // la carpeta no existe
    NotesLog log;
    std::string error;
    const std::string header = notes_log_header("lazadas");
    REQUIRE_MESSAGE(log.open(path, header, error), error);
    NoteQueue q;
    q.reset(1077.7);
    for (const Step& s : steps) {
        const NoteApplied applied = q.apply(s.order, s.car_s);
        // Fila suelta y fila del archivo dicen lo mismo.
        std::string row;
        append_notes_log_row(s.step, s.car_s, s.order, applied, c, row, NoteOrigin::Copilot);
        CHECK(row == s.expected + ",,,copiloto\n");
        log.append(s.step, s.car_s, s.order, applied, c, NoteOrigin::Copilot);
    }
    CHECK(log.rows() == 16);
    REQUIRE_MESSAGE(log.close(error), error);

    std::string text;
    {
        std::ifstream in(std::filesystem::path(path), std::ios::binary);
        text.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
    }
    // UTF-8 con BOM.
    REQUIRE(text.size() > 3);
    CHECK(static_cast<unsigned char>(text[0]) == 0xEF);
    CHECK(static_cast<unsigned char>(text[1]) == 0xBB);
    CHECK(static_cast<unsigned char>(text[2]) == 0xBF);
    const std::vector<std::string> lines = lines_of(text);
    REQUIRE(lines.size() == 4 + steps.size());
    CHECK(lines[0] == "\xEF\xBB\xBF# rally notes");
    CHECK(lines[1] == "# format=4");
    CHECK(lines[2] == "# stage=lazadas");
    CHECK(lines[3] ==
          "step,order,result,note_id,anchor_s,note,distance,distance_source,real_distance_m,car_s,"
          "erased,old_note_id,old_note,origin");
    for (std::size_t i = 0; i < steps.size(); ++i) {
        CHECK(lines[4 + i] == steps[i].expected + ",,,copiloto");
    }
    std::filesystem::remove_all(dir);
}

TEST_CASE("notes_log: an order on a full queue drops the first note and is logged as ok") {
    const std::vector<DirectionChange> c = lazadas_changes();
    NoteQueue q;
    q.reset(1077.7);
    for (int i = 0; i < kMaxNotes; ++i) {
        q.apply(corner_order(2.0 * i, NoteGrade::G6, NoteSide::Left), 0.0);
    }
    const NoteOrder order = corner_order(c[0].s_start, NoteGrade::G3, NoteSide::Left);
    const NoteApplied applied = q.apply(order, 0.0);
    REQUIRE(applied.result == NoteResult::Applied);
    std::string row;
    append_notes_log_row(5, 0.0, order, applied, c, row, NoteOrigin::Copilot);
    CHECK(row ==
          "5,curva,ok,257," + fixed3(c[0].s_start) + ",3 izquierda,,,140.000,0.000,1,,,copiloto\n");
    // Una orden fuera de rango.
    NoteDistance far = counter_distance(10);
    far.metres = 991;
    const NoteOrder bad = distance_order(far);
    row.clear();
    append_notes_log_row(6, 1.0, bad, q.apply(bad, 0.0), c, row, NoteOrigin::Bot);
    CHECK(row == "6,distancia,no valida,,,,991,contador,,1.000,0,,,bot\n");
}

TEST_CASE("notes_log: the file cannot be created in a place that does not exist") {
    NotesLog log;
    std::string error;
    // Una carpeta con nombre de archivo no se puede abrir como archivo.
    const std::filesystem::path dir = std::filesystem::temp_directory_path();
    CHECK_FALSE(log.open(dir.string(), notes_log_header("x"), error));
    CHECK_FALSE(error.empty());
}

TEST_CASE("notes_log: one file holds rows of both origins, after the format 2 columns") {
    const std::vector<DirectionChange> c = lazadas_changes();
    const std::filesystem::path dir =
        std::filesystem::temp_directory_path() / "rally_notes_log_origin_test";
    std::filesystem::remove_all(dir);
    const std::string path = (dir / "pasada-notas.csv").string();
    NotesLog log;
    std::string error;
    REQUIRE_MESSAGE(log.open(path, notes_log_header("lazadas"), error), error);
    NoteQueue q;
    q.reset(1077.7);
    const NoteOrder person = corner_order(c[0].s_start, NoteGrade::G3, NoteSide::Left);
    log.append(10, 100.0, person, q.apply(person, 100.0), c, NoteOrigin::Copilot); // una persona
    const NoteOrder bot = corner_order(c[1].s_start, NoteGrade::G5, NoteSide::Right);
    log.append(110, 120.0, bot, q.apply(bot, 120.0), c, NoteOrigin::Bot);
    const NoteOrder clear = clear_all_order();
    log.append(150, 130.0, clear, q.apply(clear, 130.0), c, NoteOrigin::Bot); // vaciar del bot
    const NoteOrder person2 = distance_order(counter_distance(10));
    log.append(300, 150.0, person2, q.apply(person2, 150.0), c, NoteOrigin::Copilot);
    REQUIRE_MESSAGE(log.close(error), error);

    std::string text;
    {
        std::ifstream in(std::filesystem::path(path), std::ios::binary);
        text.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
    }
    const std::vector<std::string> lines = lines_of(text);
    REQUIRE(lines.size() == 8);
    // La fila de nombres del 4 es la del 2 más `,old_note_id,old_note,origin`: `origin` sigue
    // siendo la última.
    const std::string v2_names =
        "step,order,result,note_id,anchor_s,note,distance,distance_source,real_distance_m,car_s,"
        "erased";
    CHECK(lines[3] == v2_names + ",old_note_id,old_note,origin");
    std::vector<std::string> origins;
    for (std::size_t i = 4; i < lines.size(); ++i) {
        // 14 columnas; vale porque ninguna nota de estas filas lleva coma.
        CHECK(std::count(lines[i].begin(), lines[i].end(), ',') == 13);
        origins.push_back(lines[i].substr(lines[i].rfind(',') + 1));
    }
    REQUIRE(origins.size() == 4);
    CHECK(origins[0] == "copiloto");
    CHECK(origins[1] == "bot");
    CHECK(origins[2] == "bot");
    CHECK(origins[3] == "copiloto");
    CHECK(lines[5].find(",curva,ok,") != std::string::npos);
    CHECK(lines[6].find(",vaciar,ok,") != std::string::npos);
    std::filesystem::remove_all(dir);
}

TEST_CASE("notes_log: correct and erase this, applied and refused, with the old note") {
    const std::vector<DirectionChange> c = lazadas_changes();
    NoteQueue q;
    q.reset(1077.7);
    std::string rows;
    auto log_order = [&](std::uint64_t step, double car_s, const NoteOrder& o) {
        append_notes_log_row(step, car_s, o, q.apply(o, car_s), c, rows, NoteOrigin::Copilot);
    };
    log_order(1, 0.0, corner_order(100.0, NoteGrade::G3, NoteSide::Left)); // id 1
    log_order(2, 0.0, mark_order(NoteMark::Long));
    log_order(3, 0.0, distance_order(counter_distance(80)));
    log_order(4, 10.0, correct_order(100.0, NoteGrade::G5, NoteSide::Right)); // id 2
    log_order(5, 150.0, correct_order(100.0, NoteGrade::G1, NoteSide::Left)); // ya pasada
    log_order(6, 150.0, correct_order(500.0, NoteGrade::G1, NoteSide::Left)); // sin nota
    log_order(7, 150.0, erase_this_order(100.0));                             // borra
    log_order(8, 150.0, erase_this_order(250.5));                             // sin nota
    const std::vector<std::string> lines = lines_of(rows);
    REQUIRE(lines.size() == 8);
    auto real = [&](double anchor) {
        double m = 0.0;
        return real_distance_after(c, anchor, m) ? fixed3(m) : std::string();
    };
    CHECK(lines[3] == "4,corregir,ok,2,100.000,5 derecha,,," + real(100.0) +
                          ",10.000,0,1,3 izquierda larga 80,copiloto");
    CHECK(lines[4] == "5,corregir,ya pasada,,100.000,1 izquierda,,," + real(100.0) +
                          ",150.000,0,2,5 derecha,copiloto");
    CHECK(lines[5] ==
          "6,corregir,sin nota,,500.000,1 izquierda,,," + real(500.0) + ",150.000,0,,,copiloto");
    CHECK(lines[6] ==
          "7,borrar esta,ok,2,100.000,5 derecha,,," + real(100.0) + ",150.000,1,,,copiloto");
    CHECK(lines[7] ==
          "8,borrar esta,sin nota,,250.500,,,," + real(250.5) + ",150.000,0,,,copiloto");
}
