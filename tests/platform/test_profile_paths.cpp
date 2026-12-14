#include "io/recording.h"
#include "platform/data_path.h"
#include "platform/profile.h"

#include <doctest/doctest.h>

#include <filesystem>
#include <fstream>
#include <process.h>
#include <string>

// Rutas de --perfiles, --car y de las claves coche y tramo de un perfil (lote 10): una sola regla
// (resolve_data_path), sobre un árbol temporal que imita el repositorio, con la carpeta del exe 4
// niveles por debajo de la raíz y con la barra final, como GetApplicationDirectory.

using namespace rally::platform;
namespace fs = std::filesystem;

namespace {

std::string u8(const fs::path& p) {
    const std::u8string s = p.u8string();
    return std::string(s.begin(), s.end());
}

// Cambia la carpeta actual y la restaura al salir (rally_tests_platform.exe a mano corre todos los
// casos en un proceso).
struct CwdGuard {
    fs::path saved = fs::current_path();
    explicit CwdGuard(const fs::path& to) { fs::current_path(to); }
    ~CwdGuard() { fs::current_path(saved); }
};

bool same_file(const std::string& a, const fs::path& b) {
    std::error_code e;
    return !a.empty() && fs::equivalent(utf8_path(a), b, e);
}

void write(const fs::path& path, const std::string& text) {
    fs::create_directories(path.parent_path());
    std::ofstream(path, std::ios::binary) << text;
}

// raíz/data/cars/x.car, raíz/data/stages/s.stage, raíz/mensajes/lote-10/perfiles/01-a.txt y la
// carpeta del exe en raíz/build/windows-release/src/Release/. Sin ningún data/ por encima.
struct Tree {
    fs::path root;
    fs::path other; // una carpeta sin relación
    std::string exe_dir;
    fs::path car;
    fs::path stage;

    explicit Tree(const std::string& tag, const std::u8string& folder_name = u8"repo") {
        const fs::path base =
            fs::temp_directory_path() / ("rally-rutas-" + tag + "-" + std::to_string(_getpid()));
        fs::remove_all(base);
        root = base / folder_name;
        other = base / "otra";
        fs::create_directories(other);
        const fs::path exe = root / "build" / "windows-release" / "src" / "Release";
        fs::create_directories(exe);
        exe_dir = u8(exe) + "\\";
        std::string text;
        std::string error;
        REQUIRE(rally::io::read_file(std::string(RALLY_SOURCE_DIR) + "/data/cars/mid_awd_turbo.car",
                                     text, error));
        car = root / "data" / "cars" / "x.car";
        write(car, text);
        REQUIRE(rally::io::read_file(std::string(RALLY_SOURCE_DIR) + "/data/stages/lazadas.stage",
                                     text, error));
        stage = root / "data" / "stages" / "s.stage";
        write(stage, text);
    }
    ~Tree() { fs::remove_all(root.parent_path()); }

    fs::path profiles() const { return root / "mensajes" / "lote-10" / "perfiles"; }
    void write_profile(const std::string& car_text, const std::string& stage_text) const {
        write(profiles() / "01-a.txt", "nombre = a\ncoche = " + car_text +
                                           "\nmundo = tramo\ntramo = " + stage_text + "\n");
    }
};

// Los casos a-e y f de una carpeta de perfiles, un coche y un tramo escritos de cierta forma.
void check_resolves(const Tree& t, const std::string& folder_arg, const std::string& car_arg,
                    const std::string& stage_arg) {
    t.write_profile(car_arg, stage_arg);
    ProfileSet set;
    std::string error;
    REQUIRE_MESSAGE(load_profiles(folder_arg, t.exe_dir, set, error), error);
    CHECK(same_file(set.folder, t.profiles()));
    REQUIRE(set.profiles.size() == 1);
    const Profile& p = set.profiles[0];
    CHECK_MESSAGE(p.error.empty(), p.error);
    CHECK(same_file(p.resolved_car, t.car));
    CHECK(same_file(p.resolved_stage, t.stage));
    // --car: la misma función.
    CHECK(same_file(resolve_data_path(car_arg, t.exe_dir), t.car));
    // La que se guarda es absoluta: F5 la relee aunque cambie la carpeta actual.
    CHECK(utf8_path(p.resolved_car).is_absolute());
    CHECK(utf8_path(p.resolved_stage).is_absolute());
}

} // namespace

TEST_CASE("profile_paths a: the current folder is the exe folder and the paths are relative") {
    const Tree t("a");
    const CwdGuard cwd(fs::path(t.exe_dir));
    check_resolves(t, "mensajes/lote-10/perfiles", "data/cars/x.car", "data/stages/s.stage");
}

TEST_CASE("profile_paths b: the current folder is the root") {
    const Tree t("b");
    const CwdGuard cwd(t.root);
    check_resolves(t, "mensajes/lote-10/perfiles", "data/cars/x.car", "data/stages/s.stage");
}

TEST_CASE("profile_paths c: the current folder is another one, unrelated") {
    const Tree t("c");
    const CwdGuard cwd(t.other);
    check_resolves(t, "mensajes/lote-10/perfiles", "data/cars/x.car", "data/stages/s.stage");
}

TEST_CASE("profile_paths d: the paths are absolute") {
    const Tree t("d");
    const CwdGuard cwd(t.other);
    check_resolves(t, u8(t.profiles()), u8(t.car), u8(t.stage));
}

TEST_CASE("profile_paths e: with backslashes instead of slashes") {
    const Tree t("e");
    const CwdGuard cwd(t.other);
    check_resolves(t, "mensajes\\lote-10\\perfiles", "data\\cars\\x.car", "data\\stages\\s.stage");
}

TEST_CASE("profile_paths f: a folder with an accent in the path") {
    const Tree t("f", u8"árbol-ñandú");
    const CwdGuard cwd(t.other);
    check_resolves(t, "mensajes/lote-10/perfiles", "data/cars/x.car", "data/stages/s.stage");
    check_resolves(t, u8(t.profiles()), u8(t.car), u8(t.stage));
}

TEST_CASE("profile_paths g: a path that does not exist says what was written and both folders") {
    const Tree t("g");
    const CwdGuard cwd(t.other);
    ProfileSet set;
    std::string error;
    CHECK_FALSE(load_profiles("mensajes/lote-10/no-existe", t.exe_dir, set, error));
    CHECK(error.find("mensajes/lote-10/no-existe") != std::string::npos);
    CHECK(error.find(u8(fs::current_path())) != std::string::npos);
    CHECK(error.find(t.exe_dir) != std::string::npos);
    // La clave coche y la clave tramo.
    t.write_profile("data/cars/no-hay.car", "data/stages/no-hay.stage");
    REQUIRE(load_profiles(u8(t.profiles()), t.exe_dir, set, error));
    REQUIRE(set.profiles.size() == 1);
    CHECK(set.profiles[0].error.find("data/cars/no-hay.car") != std::string::npos);
    CHECK(set.profiles[0].error.find(t.exe_dir) != std::string::npos);
    t.write_profile("data/cars/x.car", "data/stages/no-hay.stage");
    REQUIRE(load_profiles(u8(t.profiles()), t.exe_dir, set, error));
    CHECK(set.profiles[0].error.find("data/stages/no-hay.stage") != std::string::npos);
    CHECK(set.profiles[0].error.find(u8(fs::current_path())) != std::string::npos);
    // --car (el mensaje de DemoWorld).
    const std::string message = missing_path_message("data/cars/no-hay.car", t.exe_dir);
    CHECK(message.find("data/cars/no-hay.car") != std::string::npos);
    CHECK(message.find(u8(fs::current_path())) != std::string::npos);
    CHECK(message.find(t.exe_dir) != std::string::npos);
    CHECK(resolve_data_path("data/cars/no-hay.car", t.exe_dir) == "data/cars/no-hay.car");
}

TEST_CASE("profile_paths h: a data/cars/x.car next to the profile does not win over the "
          "repository's") {
    const Tree t("h");
    // Otro x.car, distinto, junto al perfil.
    const fs::path decoy = t.profiles() / "data" / "cars" / "x.car";
    write(decoy, "# distinto\n");
    SUBCASE("current folder: the exe folder") {
        const CwdGuard cwd(fs::path(t.exe_dir));
        check_resolves(t, "mensajes/lote-10/perfiles", "data/cars/x.car", "data/stages/s.stage");
    }
    SUBCASE("current folder: the root") {
        const CwdGuard cwd(t.root);
        check_resolves(t, "mensajes/lote-10/perfiles", "data/cars/x.car", "data/stages/s.stage");
    }
    SUBCASE("current folder: the profile's own (rule 1 says as typed: the one there wins)") {
        const CwdGuard cwd(t.profiles());
        t.write_profile("data/cars/x.car", "data/stages/s.stage");
        ProfileSet set;
        std::string error;
        REQUIRE(load_profiles(u8(t.profiles()), t.exe_dir, set, error));
        REQUIRE(set.profiles.size() == 1);
        CHECK(same_file(set.profiles[0].resolved_car, decoy));
    }
}

TEST_CASE("profile_paths: F5 after changing the current folder reads the resolved path again") {
    const Tree t("f5");
    t.write_profile("data/cars/x.car", "data/stages/s.stage");
    std::string resolved;
    {
        const CwdGuard cwd(t.root);
        ProfileSet set;
        std::string error;
        REQUIRE(load_profiles("mensajes/lote-10/perfiles", t.exe_dir, set, error));
        resolved = set.profiles[0].resolved_car;
        // --car data/cars/x.car desde la raíz: tampoco queda relativa.
        CHECK(utf8_path(resolve_data_path("data/cars/x.car", t.exe_dir)).is_absolute());
    }
    const CwdGuard elsewhere(t.other);
    std::string text;
    std::string error;
    CHECK_MESSAGE(rally::io::read_file(resolved, text, error), error);
    CHECK_FALSE(text.empty());
}
