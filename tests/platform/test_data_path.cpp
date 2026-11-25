#include "platform/data_path.h"

#include <doctest/doctest.h>

#include <filesystem>
#include <string>

// Rutas de datos de --tramo (limpieza, lote 8): una ruta del repositorio se encuentra desde la
// carpeta del exe (que está unos niveles por debajo de la raíz), sin ventana.

using namespace rally::platform;

namespace {

const std::string kRoot = RALLY_SOURCE_DIR;
const std::string kStage = "data/stages/lazadas.stage";

// Carpeta de partida: dos niveles por debajo de la raíz y que no tiene data/ dentro.
const std::string kStart = kRoot + "/tests/platform";

bool same_file(const std::string& a, const std::string& b) {
    std::error_code error;
    return std::filesystem::equivalent(utf8_path(a), utf8_path(b), error);
}

} // namespace

TEST_CASE("data_path: find_upwards finds the file of the repository from a folder below the root") {
    REQUIRE_FALSE(std::filesystem::exists(utf8_path(kStart + "/" + kStage)));
    const std::string found = find_upwards(kStart, kStage);
    REQUIRE_FALSE(found.empty());
    CHECK(same_file(found, kRoot + "/" + kStage));
}

TEST_CASE("data_path: find_upwards gives empty when the file does not exist") {
    CHECK(find_upwards(kStart, "data/stages/no_existe.stage").empty());
}

TEST_CASE("data_path: resolve_data_path searches upwards a path that is not in the current "
          "folder") {
    const std::string found = resolve_data_path(kStage, kStart);
    CHECK(same_file(found, kRoot + "/" + kStage));
}

TEST_CASE("data_path: an absolute path that exists comes back the same") {
    const std::string absolute = kRoot + "/" + kStage;
    CHECK(resolve_data_path(absolute, kStart) == absolute);
}

TEST_CASE("data_path: a path that does not exist comes back unchanged") {
    const std::string missing = "data/stages/no_existe.stage";
    CHECK(resolve_data_path(missing, kStart) == missing);
    CHECK(resolve_data_path("", kStart).empty());
}
