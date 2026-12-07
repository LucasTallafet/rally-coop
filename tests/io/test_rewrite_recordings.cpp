#include "io/recording.h"
#include "io/replay.h"
#include "sim/jolt_runtime.h"
#include "sim/sim_version.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <string>
#include <system_error>
#include <vector>

// Herramienta para reescribir el pie de las grabaciones de tests/data/recordings sin cambiar su
// formato (lote 10, grabaciones-v9). La usa quien cambia la fisica (`manejo-1`):
//   RALLY_REWRITE_RECORDINGS=tests/data/recordings rally_tests_io -tc="rewrite_recordings: tool*"
// Sin la variable no escribe nada. Nunca escribe en docs/manejo/ (las sesiones de Lucas no se
// reescriben: `05`, 2026-11-19 y 2026-11-24).

namespace fs = std::filesystem;

using rally::io::Recording;

namespace {

enum class Outcome { Unchanged, Rewritten, NotRun, Incomplete, Unparseable, Failed };

struct FileReport {
    std::string name;
    Outcome outcome = Outcome::Unchanged;
    std::string text; // la linea que se muestra al usuario
};

std::string hex(std::uint64_t value) {
    char buffer[32];
    std::snprintf(buffer, sizeof(buffer), "0x%016llx", static_cast<unsigned long long>(value));
    return buffer;
}

// Lo que dice el pie: vuelta, carretera, pasada del tramo y hash de las acciones.
std::string describe(const Recording& r) {
    const rally::io::RecordingFooter& f = r.footer;
    std::string text = "formato " + std::to_string(r.header.format_version) + ", simulacion " +
                       std::to_string(r.header.sim_version) + ", pasos " +
                       std::to_string(f.total_steps) + ", hash " + hex(f.final_hash) + ", vuelta " +
                       std::to_string(f.timed_steps) + ", carretera " +
                       std::to_string(f.road.last_run) + " pasos (" +
                       std::to_string(f.road.last_resets) + " recolocaciones, " +
                       std::to_string(f.road.runs) + " pasadas)";
    if (r.header.format_version >= 8) {
        text += ", tramo " + std::to_string(f.stage.steps) + " pasos (" +
                std::to_string(f.stage.resets) + " recolocaciones, " +
                std::to_string(f.stage.shortcuts) + " atajos)";
    }
    if (r.header.format_version >= 7) {
        text += ", acciones " + hex(f.actions_hash);
    }
    return text;
}

// true si `path` es `root` o cae dentro. Compara rutas canonicas, sin distinguir mayusculas.
bool has_docs_manejo(const fs::path& path) {
    std::error_code ec;
    std::string s = fs::weakly_canonical(path, ec).lexically_normal().generic_string();
    std::transform(s.begin(), s.end(), s.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    s += "/";
    return s.find("/docs/manejo/") != std::string::npos;
}

bool is_inside(const fs::path& path, const fs::path& root) {
    std::error_code ec;
    auto lower = [](fs::path p) {
        std::string s = p.lexically_normal().generic_string();
        std::transform(s.begin(), s.end(), s.begin(),
                       [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        while (s.size() > 1 && s.back() == '/') {
            s.pop_back();
        }
        return s;
    };
    const std::string a = lower(fs::weakly_canonical(path, ec));
    const std::string b = lower(fs::weakly_canonical(root, ec));
    return a == b || a.rfind(b + "/", 0) == 0;
}

// Regla de "hay que reescribir el pie" (revision, cambio 2): la version de la simulacion no es la
// actual o difiere un campo del pie que guarda el formato (road desde el 6, actions_hash desde el
// 7, stage desde el 8, como `serialize`). La zona y el tramo distintos no cuentan. Solo la usan
// estos tests; `ReplayResult::hash_ok` no vale: salta la comparacion si la zona es otra y exige
// la version actual, y tras cambiar la fisica una grabacion puede conservar su hash con otra
// version. Lo buscado en src/io: no hay ninguna comparacion del pie reutilizable (replay() las
// encadena inline, replay.cpp).
bool footer_differs(const Recording& recording, const rally::io::ReplayResult& result) {
    const rally::io::RecordingFooter& f = recording.footer;
    const std::uint32_t format = recording.header.format_version;
    return recording.header.sim_version != rally::sim::kSimVersion || !f.complete ||
           f.total_steps != result.steps || f.final_hash != result.hash ||
           f.timed_steps != result.timed_steps || (format >= 6 && f.road != result.road) ||
           (format >= 7 && result.actions_ran && f.actions_hash != result.actions_hash) ||
           (format >= 8 && f.stage != result.stage);
}
fs::path manejo_dir() { return fs::path(RALLY_SOURCE_DIR) / "docs" / "manejo"; }

// Repite cada .rrec de `dir` (en orden de nombre). Con `write`, reescribe en su sitio las que no
// dan su pie, con su mismo formato.
std::vector<FileReport> rewrite_folder(const fs::path& dir, bool write) {
    std::vector<fs::path> files;
    for (const fs::directory_entry& entry : fs::directory_iterator(dir)) {
        if (entry.is_regular_file() && entry.path().extension() == ".rrec") {
            files.push_back(entry.path());
        }
    }
    std::sort(files.begin(), files.end());
    std::vector<FileReport> reports;
    for (const fs::path& file : files) {
        FileReport report;
        report.name = file.filename().string();
        std::string bytes;
        std::string error;
        if (!rally::io::read_file(file.string(), bytes, error)) {
            report.outcome = Outcome::Unparseable;
            report.text = error;
            reports.push_back(report);
            continue;
        }
        const rally::io::ParseResult parsed = rally::io::parse(bytes);
        if (!parsed.ok) {
            report.outcome = Outcome::Unparseable;
            report.text = "no se puede leer: " + parsed.error;
            reports.push_back(report);
            continue;
        }
        const Recording& original = parsed.recording;
        if (!original.footer.complete) {
            report.outcome = Outcome::Incomplete;
            report.text = "incompleta: no se escribe";
            reports.push_back(report);
            continue;
        }
        const rally::io::ReplayResult first = rally::io::replay(original);
        if (!first.ran) {
            report.outcome = Outcome::NotRun;
            report.text = "no se puede repetir: " + first.problem;
            reports.push_back(report);
            continue;
        }
        if (!footer_differs(original, first)) {
            report.outcome = Outcome::Unchanged;
            report.text = "sin cambios (" + describe(original) + ")";
            reports.push_back(report);
            continue;
        }
        Recording rewritten = original;
        const rally::io::ReplayResult second = rally::io::rewrite_footer(rewritten, true);
        const std::string out_bytes = rally::io::serialize(rewritten);
        const rally::io::ParseResult reread = rally::io::parse(out_bytes);
        bool good = second.ran && reread.ok &&
                    reread.recording.header.format_version == original.header.format_version &&
                    reread.recording.header.zone_hash == original.header.zone_hash &&
                    reread.recording.header.world == original.header.world;
        if (good) {
            const rally::io::ReplayResult check = rally::io::replay(reread.recording);
            good = check.ran && !footer_differs(reread.recording, check);
        }
        if (!good) {
            report.outcome = Outcome::Failed;
            report.text = "la reescritura no se relee igual: no se escribe";
            reports.push_back(report);
            continue;
        }
        if (write && !rally::io::write_file(file.string(), out_bytes, error)) {
            report.outcome = Outcome::Failed;
            report.text = "no se puede escribir: " + error;
            reports.push_back(report);
            continue;
        }
        report.outcome = Outcome::Rewritten;
        report.text = std::string(write ? "reescrita" : "habria que reescribirla") + ": " +
                      describe(original) + " -> " + describe(reread.recording);
        reports.push_back(report);
    }
    return reports;
}

std::string read_all(const fs::path& path) {
    std::string bytes;
    std::string error;
    REQUIRE_MESSAGE(rally::io::read_file(path.string(), bytes, error), error);
    return bytes;
}

fs::path fresh_dir(const char* name) {
    const fs::path dir = fs::path(RALLY_TESTS_OUT_DIR) / "rewrite_recordings" / name;
    std::error_code ec;
    fs::remove_all(dir, ec);
    fs::create_directories(dir);
    return dir;
}

fs::path data_recording(const char* name) {
    return fs::path(RALLY_TEST_DATA_DIR) / "recordings" / name;
}

// Copia `name` de tests/data en `dir` con el pie estropeado (otro hash, otro tiempo de vuelta y
// otra carretera; los pasos totales no: parse() los comprueba contra las entradas).
fs::path write_broken_copy(const fs::path& dir, const char* name) {
    const rally::io::ParseResult parsed = rally::io::parse(read_all(data_recording(name)));
    REQUIRE_MESSAGE(parsed.ok, parsed.error);
    Recording broken = parsed.recording;
    broken.footer.final_hash ^= 0x5a5a5a5a5a5a5a5aULL;
    broken.footer.timed_steps += 7;
    broken.footer.road.last_run += 11;
    broken.footer.road.runs += 1;
    const fs::path target = dir / name;
    std::string error;
    REQUIRE_MESSAGE(rally::io::write_file(target.string(), rally::io::serialize(broken), error),
                    error);
    return target;
}

} // namespace

TEST_CASE("rewrite_recordings: tool, only when RALLY_REWRITE_RECORDINGS is set") {
    char* value = nullptr;
    std::size_t size = 0;
    if (_dupenv_s(&value, &size, "RALLY_REWRITE_RECORDINGS") != 0 || value == nullptr) {
        MESSAGE("RALLY_REWRITE_RECORDINGS sin definir: no se reescribe nada");
        return;
    }
    fs::path dir = value;
    std::free(value);
    if (dir.is_relative()) {
        dir = fs::path(RALLY_SOURCE_DIR) / dir; // ctest corre en build/<preset>/tests/io
    }
    REQUIRE_MESSAGE(!has_docs_manejo(dir),
                    "RALLY_REWRITE_RECORDINGS apunta a docs/manejo/: las sesiones de Lucas no "
                    "se reescriben (05, 2026-11-19 y 2026-11-24)");
    REQUIRE_MESSAGE(fs::is_directory(dir), "RALLY_REWRITE_RECORDINGS no es una carpeta");
    const rally::sim::JoltRuntime runtime;
    for (const FileReport& report : rewrite_folder(dir, true)) {
        MESSAGE(report.name << ": " << report.text);
        const bool fine =
            report.outcome == Outcome::Unchanged || report.outcome == Outcome::Rewritten;
        CHECK_MESSAGE(fine, report.name << ": " << report.text);
    }
}

TEST_CASE("rewrite_recordings: docs/manejo is never a target") {
    CHECK(has_docs_manejo(fs::path("C:/otra/copia/docs/Manejo/sesiones")));
    CHECK_FALSE(has_docs_manejo(fs::path(RALLY_TEST_DATA_DIR) / "recordings"));
    CHECK(is_inside(manejo_dir(), manejo_dir()));
    CHECK(is_inside(manejo_dir() / "sesiones" / "2026-10-14", manejo_dir()));
    CHECK(is_inside(fs::path(RALLY_SOURCE_DIR) / "DOCS" / "Manejo" / "x" / ".." / "sesiones",
                    manejo_dir()));
    CHECK_FALSE(is_inside(fs::path(RALLY_SOURCE_DIR) / "docs" / "manejo2", manejo_dir()));
    CHECK_FALSE(is_inside(fs::path(RALLY_TEST_DATA_DIR) / "recordings", manejo_dir()));
}

TEST_CASE("rewrite_recordings: a road_run with a broken footer comes back byte for byte") {
    const rally::sim::JoltRuntime runtime;
    const fs::path dir = fresh_dir("rewrite_road_run");
    const fs::path target = write_broken_copy(dir, "road_run.rrec");
    const std::string original = read_all(data_recording("road_run.rrec"));
    REQUIRE(read_all(target) != original);
    const std::vector<FileReport> reports = rewrite_folder(dir, true);
    REQUIRE(reports.size() == 1);
    CHECK_MESSAGE(reports[0].outcome == Outcome::Rewritten, reports[0].text);
    MESSAGE(reports[0].text);
    CHECK(read_all(target) == original);
    const rally::io::ParseResult back = rally::io::parse(read_all(target));
    REQUIRE(back.ok);
    CHECK(back.recording.header.format_version == 6);
    // Una segunda pasada ya no encuentra nada que reescribir.
    const std::vector<FileReport> again = rewrite_folder(dir, true);
    REQUIRE(again.size() == 1);
    CHECK(again[0].outcome == Outcome::Unchanged);
    CHECK(read_all(target) == original);
}

TEST_CASE("rewrite_recordings: the other zone recording keeps its zone and its header") {
    const rally::sim::JoltRuntime runtime;
    const fs::path dir = fresh_dir("rewrite_other_zone");
    const fs::path target = write_broken_copy(dir, "zone_lap_other_zone.rrec");
    const std::string original = read_all(data_recording("zone_lap_other_zone.rrec"));
    REQUIRE(read_all(target) != original);
    const std::vector<FileReport> reports = rewrite_folder(dir, true);
    REQUIRE(reports.size() == 1);
    CHECK_MESSAGE(reports[0].outcome == Outcome::Rewritten, reports[0].text);
    CHECK(read_all(target) == original);
    const rally::io::ParseResult back = rally::io::parse(read_all(target));
    REQUIRE(back.ok);
    const rally::io::ReplayResult replayed = rally::io::replay(back.recording);
    CHECK(replayed.ran);
    CHECK(replayed.zone_mismatch);
    CHECK(back.recording.header.zone_hash == 0x0e45e3b127ff4a6aULL);
}

TEST_CASE("rewrite_recordings: a folder with nothing to change is not written") {
    const rally::sim::JoltRuntime runtime;
    const fs::path dir = fresh_dir("rewrite_nothing");
    for (const char* name : {"zone_lap_other_zone.rrec", "actions_v7.rrec"}) {
        fs::copy_file(data_recording(name), dir / name);
    }
    std::vector<std::string> before;
    std::vector<fs::file_time_type> times;
    for (const fs::directory_entry& e : fs::directory_iterator(dir)) {
        before.push_back(read_all(e.path()));
        times.push_back(fs::last_write_time(e.path()));
    }
    const std::vector<FileReport> reports = rewrite_folder(dir, true);
    REQUIRE(reports.size() == 2);
    for (const FileReport& report : reports) {
        CHECK_MESSAGE(report.outcome == Outcome::Unchanged, report.name << ": " << report.text);
    }
    std::size_t i = 0;
    for (const fs::directory_entry& e : fs::directory_iterator(dir)) {
        CHECK(read_all(e.path()) == before[i]);
        CHECK(fs::last_write_time(e.path()) == times[i]);
        ++i;
    }
}

TEST_CASE("rewrite_recordings: incomplete and unreadable files are reported, not written") {
    const rally::sim::JoltRuntime runtime;
    const fs::path dir = fresh_dir("rewrite_incomplete");
    rally::io::ParseResult parsed = rally::io::parse(read_all(data_recording("road_run.rrec")));
    REQUIRE(parsed.ok);
    parsed.recording.footer.complete = false;
    const std::string incomplete = rally::io::serialize(parsed.recording);
    std::string error;
    REQUIRE(rally::io::write_file((dir / "a_incomplete.rrec").string(), incomplete, error));
    REQUIRE(rally::io::write_file((dir / "b_garbage.rrec").string(), "no es una grabacion", error));
    const std::vector<FileReport> reports = rewrite_folder(dir, true);
    REQUIRE(reports.size() == 2);
    CHECK(reports[0].outcome == Outcome::Incomplete);
    CHECK(reports[1].outcome == Outcome::Unparseable);
    CHECK(read_all(dir / "a_incomplete.rrec") == incomplete);
    CHECK(read_all(dir / "b_garbage.rrec") == "no es una grabacion");
}

TEST_CASE("rewrite_recordings: the rule is the version or any field of the footer") {
    const rally::sim::JoltRuntime runtime;
    const rally::io::ParseResult parsed =
        rally::io::parse(read_all(data_recording("road_run.rrec")));
    REQUIRE(parsed.ok);
    const Recording& r = parsed.recording;
    const rally::io::ReplayResult result = rally::io::replay(r);
    REQUIRE(result.ran);
    CHECK_FALSE(footer_differs(r, result));
    Recording other = r;
    other.header.sim_version = rally::sim::kSimVersion + 1;
    CHECK(footer_differs(other, result));
    other = r;
    other.footer.final_hash ^= 1;
    CHECK(footer_differs(other, result));
    other = r;
    other.footer.timed_steps += 1;
    CHECK(footer_differs(other, result));
    other = r;
    other.footer.road.runs += 1;
    CHECK(footer_differs(other, result));
    other = r;
    other.footer.total_steps += 1;
    CHECK(footer_differs(other, result));
    other = r;
    other.footer.complete = false;
    CHECK(footer_differs(other, result));
    // La zona o el tramo distintos no cuentan.
    other = r;
    other.header.zone_hash ^= 1;
    other.header.stage_ground_hash ^= 1;
    CHECK_FALSE(footer_differs(other, result));
}
