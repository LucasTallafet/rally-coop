// Pendientes del lote 10: una grabación y perfiles.csv en una carpeta con tilde (ñ, ú, á) se
// escriben y se vuelven a leer. Cubre la ruta UTF-8 de io::write_file/read_file y de
// append_profile_row. NO cubre el fallo real de una ruta con tilde en el PC de Lucas:
// GetApplicationDirectory llega en ANSI y se lee como UTF-8 (docs/progreso.md), y eso no se
// puede reproducir aquí sin ventana ni cambiar dónde van las grabaciones.

#include "io/recording.h"
#include "platform/profile.h"

#include <doctest/doctest.h>

#include <filesystem>
#include <string>

using namespace rally;
using namespace rally::platform;
namespace fs = std::filesystem;

TEST_CASE("tilde_paths: a recording and perfiles.csv in a folder with accents are written and "
          "read back") {
    const fs::path dir = fs::temp_directory_path() / u8"rally_prueba_ñandú_á";
    std::error_code ec;
    fs::remove_all(dir, ec);
    const auto utf8 = [](const fs::path& p) {
        const std::u8string s = p.u8string();
        return std::string(s.begin(), s.end());
    };

    // La grabación.
    io::Recording rec;
    rec.header.commit = "prueba";
    rec.footer.complete = true;
    const std::string bytes = io::serialize(rec);
    const std::string rrec = utf8(dir / "grabaciones" / "20261214-183005.rrec");
    std::string error;
    REQUIRE_MESSAGE(io::write_file(rrec, bytes, error), error);
    CHECK(fs::exists(dir / "grabaciones" / "20261214-183005.rrec"));
    std::string back;
    REQUIRE_MESSAGE(io::read_file(rrec, back, error), error);
    CHECK(back == bytes);
    const io::ParseResult parsed = io::parse(back);
    CHECK_MESSAGE(parsed.ok, parsed.error);

    // perfiles.csv, con un nombre de perfil con tildes.
    RecordingTag tag;
    tag.valid = true;
    tag.stamp = "2026-12-14 18:30:05";
    tag.profile_file = "01-alabeo-nuevo.txt";
    tag.profile_name = "Ñandú ágil";
    const std::string csv = utf8(dir / "grabaciones" / "perfiles.csv");
    REQUIRE_MESSAGE(append_profile_row(csv, tag, "20261214-183005.rrec", error), error);
    REQUIRE_MESSAGE(append_profile_row(csv, tag, "20261214-183100.rrec", error), error);
    std::string text;
    REQUIRE_MESSAGE(io::read_file(csv, text, error), error);
    CHECK(text == profile_csv_header() + profile_csv_row(tag, "20261214-183005.rrec") +
                      profile_csv_row(tag, "20261214-183100.rrec"));
    CHECK(text.find("Ñandú ágil") != std::string::npos);

    fs::remove_all(dir, ec);
}
