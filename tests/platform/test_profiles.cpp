#include "io/recording.h"
#include "platform/data_path.h"
#include "platform/demo_profile_keys.h"
#include "platform/key_effects.h"
#include "platform/keys.h"
#include "platform/profile.h"
#include "platform/profile_banner.h"
#include "platform/screen_layout.h"
#include "platform/ui_text.h"
#include "platform/world_desc.h"

#include <doctest/doctest.h>

#include <filesystem>
#include <fstream>
#include <process.h>
#include <string>
#include <vector>

// Perfiles de prueba (lote 10, tarea perfiles-prueba), sin ventana. Los 15 perfiles del consultor
// están en tests/platform/data/perfiles, tal cual; los coches y los tramos que citan son los del
// repositorio.

using namespace rally::platform;

namespace {

const std::string kRoot = RALLY_SOURCE_DIR;
const std::string kProfilesDir = kRoot + "/tests/platform/data/perfiles";
// Como la carpeta del exe real: con la barra final y varios niveles por debajo de la raíz.
const std::string kExeDir = kRoot + "/build/windows-release/src/Release/";

ProfileSet load_all() {
    ProfileSet set;
    std::string error;
    REQUIRE_MESSAGE(load_profiles(kProfilesDir, kExeDir, set, error), error);
    return set;
}

// El estado de partida: ajustes por defecto, zona, el coche por defecto del repositorio.
PlayState default_state() {
    PlayState state;
    state.car_path = find_upwards(kExeDir, "data/cars/mid_awd_turbo.car");
    REQUIRE_FALSE(state.car_path.empty());
    std::string error;
    REQUIRE(rally::io::read_file(state.car_path, state.car_text, error));
    state.car =
        rally::sim::load_car_or_abort(state.car_text, state.car_path, rally::sim::CarKeys::Full);
    return state;
}

// Lo que va a la cabecera de la grabación (sin construir el mundo): la descripción, el coche, los
// ajustes y el texto de las acciones (el mismo en todos).
struct Header {
    std::string world;
    std::string car_text;
    std::string settings;
    std::string actions;
    bool operator==(const Header&) const = default;
};

Header header_of(const PlayState& state) {
    Header h;
    h.world = rally::io::serialize_world(
        describe_world(state.mode, state.stage, state.car, state.settings));
    h.car_text = state.car_text;
    h.settings = recording_settings_text(state.settings);
    h.actions = "acciones";
    return h;
}

void apply_ok(const Profile& profile, PlayState& state) {
    const ProfileApplied applied = apply_profile(profile, state, kExeDir);
    REQUIRE_MESSAGE(applied.ok, applied.error);
    CHECK(applied.rebuild == Rebuild::Describe);
}

// El estado en que main.cpp deja el juego con --car <coche> --tramo <tramo> y las teclas del
// perfil pulsadas una a una, con las mismas funciones que los manejadores de las teclas.
PlayState by_keys(const Profile& p) {
    PlayState s = default_state();
    if (p.car_path) {
        s.car_path = p.resolved_car;
        std::string read_error;
        REQUIRE(rally::io::read_file(s.car_path, s.car_text, read_error));
        s.car = rally::sim::load_car_or_abort(s.car_text, s.car_path, rally::sim::CarKeys::Full);
    }
    if (p.stage_path) {
        s.stage.path = p.resolved_stage; // --tramo
    }
    if (p.world == WorldKind::Stage) {
        const StageFile file = load_stage_file(s.stage.path, kExeDir);
        const WorldStep step = advance_world_kind(s.mode, s.stage, file); // K
        REQUIRE_MESSAGE(step.changed, step.message);
    } else if (p.world == WorldKind::Arena) {
        StageFile none;
        advance_world_kind(s.mode, s.stage, none); // K desde la zona sin tramo no llega al recinto
    }
    if (p.irregular && s.stage.has_irregularity() && s.stage.flat == *p.irregular) {
        toggle_irregularity(s.stage); // U en el tramo
    }
    if (p.road && s.mode.road_surface != *p.road) {
        toggle_road_surface(s.mode); // U en la zona
    }
    if (p.road_start && s.mode.road_start != *p.road_start) {
        toggle_zone_start(s.mode); // Y
    }
    if (p.abs && s.settings.abs != *p.abs) {
        toggle_abs(s.settings); // 1
    }
    for (int i = 0; p.traction && s.settings.traction != *p.traction && i < 3; ++i) {
        cycle_traction(s.settings); // 2
    }
    for (int i = 0; p.suspension && s.settings.suspension != *p.suspension && i < 3; ++i) {
        cycle_suspension(s.settings); // 3
    }
    if (p.sequential && s.settings.sequential != *p.sequential) {
        toggle_gearbox(s.settings); // F2
    }
    if (p.steer_assist && s.settings.steer_assist != *p.steer_assist) {
        toggle_steer_assist(s.settings); // F6
    }
    for (int i = 0;
         p.sensitivity_pct && s.settings.steer_sensitivity_pct != *p.sensitivity_pct && i < 20;
         ++i) {
        step_sensitivity(s.settings,
                         *p.sensitivity_pct < s.settings.steer_sensitivity_pct ? -1 : 1);
    }
    if (p.bot) {
        s.bot = *p.bot; // F
    }
    return s;
}

} // namespace

TEST_CASE("profiles: the reader accepts the 15 profiles of the test and sorts them by file name") {
    const ProfileSet set = load_all();
    REQUIRE(set.profiles.size() == 15); // LEEME.md no cuenta: solo .txt
    for (std::size_t i = 0; i < set.profiles.size(); ++i) {
        INFO(set.profiles[i].file, ": ", set.profiles[i].error);
        CHECK(set.profiles[i].error.empty());
        CHECK_FALSE(set.profiles[i].name.empty());
        CHECK_FALSE(set.profiles[i].look.empty());
        if (i > 0) {
            CHECK(set.profiles[i - 1].file < set.profiles[i].file);
        }
    }
    CHECK(set.profiles.front().file.substr(0, 3) == "01-");
    CHECK(set.profiles.back().file.substr(0, 3) == "15-");
}

TEST_CASE(
    "profiles: the reader rejects with file and line an unknown key, a value out of range and "
    "a file without nombre") {
    Profile p;
    std::string error;
    CHECK_FALSE(parse_profile("nombre = a\n# nada\nvelocidad = 3\n", "x.txt", p, error));
    CHECK(error == "x.txt, línea 3: clave desconocida 'velocidad'");
    CHECK_FALSE(parse_profile("nombre = a\nsensibilidad = 55\n", "x.txt", p, error));
    CHECK(error.find("x.txt, línea 2") == 0);
    CHECK(error.find("sensibilidad") != std::string::npos);
    CHECK_FALSE(parse_profile("nombre = a\nsensibilidad = 160\n", "x.txt", p, error));
    CHECK_FALSE(parse_profile("nombre = a\ncontrol_traccion = medio\n", "x.txt", p, error));
    CHECK(error.find("línea 2") != std::string::npos);
    CHECK_FALSE(parse_profile("abs = si\n", "x.txt", p, error));
    CHECK(error.find("x.txt") == 0);
    CHECK(error.find("nombre") != std::string::npos);
    CHECK_FALSE(parse_profile("nombre = a\nabs = si\nabs = no\n", "x.txt", p, error));
    CHECK(error.find("línea 3") != std::string::npos);
    CHECK_FALSE(parse_profile("nombre = a\nabs si\n", "x.txt", p, error));
    // Las claves que solo valen en un mundo.
    CHECK_FALSE(parse_profile("nombre = a\nmundo = zona\ntramo = data/stages/sierra.stage\n",
                              "x.txt", p, error));
    CHECK(error.find("línea 3") != std::string::npos);
    CHECK_FALSE(parse_profile("nombre = a\nmundo = tramo\ncarretera = grava\n", "x.txt", p, error));
    CHECK_FALSE(parse_profile("nombre = a\nsalida = recta\n", "x.txt", p, error));
    // Y uno bueno, con comentarios y BOM.
    CHECK(parse_profile("\xEF\xBB\xBFnombre = a # un nombre\nmirar = b\nsensibilidad = 60\n",
                        "x.txt", p, error));
    CHECK(p.name == "a");
    CHECK(p.sensitivity_pct == 60);
}

TEST_CASE("profiles: a folder with a profile whose car does not exist loads the others and marks "
          "the broken one with both folders") {
    namespace fs = std::filesystem;
    const fs::path dir =
        fs::temp_directory_path() / ("rally-perfiles-rotos-" + std::to_string(_getpid()));
    fs::remove_all(dir);
    fs::create_directories(dir);
    {
        std::ofstream(dir / "01-bueno.txt")
            << "nombre = bueno\ncoche = data/cars/mid_awd_turbo.car\n";
        std::ofstream(dir / "02-roto.txt") << "nombre = roto\ncoche = data/cars/no-existe.car\n";
        std::ofstream(dir / "LEEME.md") << "nada\n";
    }
    ProfileSet set;
    std::string error;
    const std::u8string folder = dir.u8string();
    REQUIRE(load_profiles(std::string(folder.begin(), folder.end()), kExeDir, set, error));
    fs::remove_all(dir);
    REQUIRE(set.profiles.size() == 2);
    CHECK(set.profiles[0].error.empty());
    CHECK_FALSE(set.profiles[1].error.empty());
    CHECK(set.profiles[1].error.find("no-existe.car") != std::string::npos);
    CHECK(set.profiles[1].error.find("carpeta actual") != std::string::npos);
    CHECK(set.profiles[1].error.find(kExeDir) != std::string::npos);
    // Y no se aplica: nada cambia.
    PlayState state = default_state();
    const PlayState before = state;
    const ProfileApplied applied = apply_profile(set.profiles[1], state, kExeDir);
    CHECK_FALSE(applied.ok);
    CHECK(applied.rebuild == Rebuild::None);
    CHECK(take_snapshot(state.settings, state.mode, state.stage, state.car_path, state.bot) ==
          take_snapshot(before.settings, before.mode, before.stage, before.car_path, before.bot));
}

TEST_CASE("profiles: applying a profile equals pressing its keys one by one") {
    const ProfileSet set = load_all();
    for (const Profile& profile : set.profiles) {
        INFO(profile.file);
        PlayState applied = default_state();
        apply_ok(profile, applied);
        const PlayState keys = by_keys(profile);
        // Campo a campo, todo lo que fija el perfil...
        CHECK(profile_matches(profile, applied));
        CHECK(profile_matches(profile, keys));
        // ...y el estado entero y la cabecera de la grabación.
        CHECK(take_snapshot(applied.settings, applied.mode, applied.stage, applied.car_path,
                            applied.bot) ==
              take_snapshot(keys.settings, keys.mode, keys.stage, keys.car_path, keys.bot));
        CHECK(applied.settings == keys.settings);
        CHECK(applied.mode.kind() == keys.mode.kind());
        CHECK(applied.mode.road_surface == keys.mode.road_surface);
        CHECK(applied.mode.road_start == keys.mode.road_start);
        CHECK(applied.stage.path == keys.stage.path);
        CHECK(applied.stage.flat == keys.stage.flat);
        CHECK(applied.car_path == keys.car_path);
        CHECK(applied.bot == keys.bot);
        CHECK(header_of(applied) == header_of(keys));
    }
}

TEST_CASE("profiles: walking 01 to 15 and back to 01 gives each profile's header from the default "
          "state") {
    const ProfileSet set = load_all();
    std::vector<Header> from_default;
    for (const Profile& profile : set.profiles) {
        PlayState fresh = default_state();
        apply_ok(profile, fresh);
        from_default.push_back(header_of(fresh));
    }
    PlayState walking = default_state();
    const std::size_t count = set.profiles.size();
    for (std::size_t step = 0; step <= count; ++step) {
        const std::size_t index = step % count; // ..., 15, y de vuelta a 01
        const Profile& profile = set.profiles[index];
        INFO("paso ", step, ": ", profile.file);
        apply_ok(profile, walking);
        CHECK(profile_matches(profile, walking));
        CHECK(header_of(walking) == from_default[index]);
    }
}

TEST_CASE("profiles: a failing profile changes nothing and asks for no rebuild") {
    namespace fs = std::filesystem;
    const fs::path dir =
        fs::temp_directory_path() / ("rally-perfiles-todo-o-nada-" + std::to_string(_getpid()));
    fs::remove_all(dir);
    fs::create_directories(dir);
    std::ofstream(dir / "malo.car") << "esto no es un coche\n";
    std::ofstream(dir / "malo.stage") << "esto no es un tramo\n";
    const auto u8 = [](const fs::path& p) {
        const std::u8string s = p.u8string();
        return std::string(s.begin(), s.end());
    };
    PlayState state = default_state();
    state.settings.abs = true;
    const auto shot = [&state] {
        return take_snapshot(state.settings, state.mode, state.stage, state.car_path, state.bot);
    };
    const ProfileSnapshot before = shot();
    const std::string car_text = state.car_text;

    Profile bad_car;
    bad_car.file = "a.txt";
    bad_car.name = "a";
    bad_car.abs = false;
    bad_car.traction = rally::sim::TractionControl::High;
    bad_car.car_path = "x";
    bad_car.resolved_car = u8(dir / "malo.car"); // existe, pero no es un .car
    ProfileApplied r = apply_profile(bad_car, state, kExeDir);
    CHECK_FALSE(r.ok);
    CHECK(r.rebuild == Rebuild::None);
    CHECK(shot() == before);

    Profile missing_car = bad_car;
    missing_car.resolved_car = u8(dir / "no-hay.car");
    r = apply_profile(missing_car, state, kExeDir);
    CHECK_FALSE(r.ok);
    CHECK(shot() == before);

    Profile bad_stage;
    bad_stage.file = "b.txt";
    bad_stage.name = "b";
    bad_stage.world = WorldKind::Stage;
    bad_stage.stage_path = "x";
    bad_stage.resolved_stage = u8(dir / "malo.stage");
    bad_stage.abs = false;
    r = apply_profile(bad_stage, state, kExeDir);
    CHECK_FALSE(r.ok);
    CHECK(r.rebuild == Rebuild::None);
    CHECK(shot() == before);
    CHECK(state.car_text == car_text);
    CHECK(state.settings.abs);
    fs::remove_all(dir);

    // Un perfil bueno aplicado dos veces seguidas pide una reconstrucción las dos: cada grabación
    // corresponde a un perfil.
    const ProfileSet set = load_all();
    for (int i = 0; i < 2; ++i) {
        const ProfileApplied ok = apply_profile(set.profiles[0], state, kExeDir);
        CHECK(ok.ok);
        CHECK(ok.rebuild == Rebuild::Describe);
    }
}

TEST_CASE("profiles: the two keys need the car stopped or the game paused") {
    const ActionRef next = action(ProfileAction::Next);
    const ActionRef previous = action(ProfileAction::Previous);
    CHECK(action_needs_stop(next));
    CHECK(action_needs_stop(previous));
    for (const ActionRef key : {next, previous}) {
        CHECK(key_press_outcome(key, true, make_key_gate(2.1 / 3.6, false)) == KeyPress::Blocked);
        CHECK(key_press_outcome(key, true, make_key_gate(1.9 / 3.6, false)) == KeyPress::Fire);
        CHECK(key_press_outcome(key, true, make_key_gate(30.0, true)) == KeyPress::Fire);
        CHECK(key_press_outcome(key, false, make_key_gate(0.0, false)) == KeyPress::Idle);
    }
    CHECK(next_profile_index(14, 15, 1) == 0);
    CHECK(next_profile_index(0, 15, -1) == 14);
    CHECK(next_profile_index(3, 15, 1) == 4);
}

TEST_CASE("profiles: perfiles.csv has one row per written recording with the right profile and "
          "the modified mark") {
    namespace fs = std::filesystem;
    const fs::path dir =
        fs::temp_directory_path() / ("rally-perfiles-csv-" + std::to_string(_getpid()));
    fs::remove_all(dir);
    const std::u8string csv8 = (dir / "grabaciones" / "perfiles.csv").u8string();
    const std::string csv(csv8.begin(), csv8.end());

    const ProfileSet set = load_all();
    PlayState state = default_state();
    apply_ok(set.profiles[0], state);
    const ProfileSnapshot applied =
        take_snapshot(state.settings, state.mode, state.stage, state.car_path, state.bot);
    const auto modified = [&] {
        return applied !=
               take_snapshot(state.settings, state.mode, state.stage, state.car_path, state.bot);
    };
    CHECK_FALSE(modified());
    // Pulsar 2 tres veces vuelve a lo mismo: no es una modificación.
    for (int i = 0; i < 3; ++i) {
        cycle_traction(state.settings);
    }
    CHECK_FALSE(modified());
    toggle_abs(state.settings);
    CHECK(modified());
    toggle_abs(state.settings);
    state.mode.blind_surface = rally::sim::Surface::Dirt; // G: el perfil no lo fija, pero se ve
    CHECK(modified());

    RecordingTag tag;
    tag.valid = true;
    tag.stamp = "2026-12-14 18:30:05";
    tag.profile_file = set.profiles[0].file;
    tag.profile_name = set.profiles[0].name;
    tag.modified = false;
    CHECK_FALSE(should_log_row(false, tag)); // sin pasos no hay .rrec: no hay fila
    CHECK_FALSE(should_log_row(true, RecordingTag{}));
    REQUIRE(should_log_row(true, tag));
    std::string error;
    REQUIRE_MESSAGE(append_profile_row(csv, tag, "20261214-183005.rrec", error), error);
    tag.profile_file = set.profiles[7].file;
    tag.profile_name = "con, coma y \"comillas\"";
    tag.modified = true;
    REQUIRE_MESSAGE(append_profile_row(csv, tag, "20261214-183100.rrec", error), error);

    std::string text;
    REQUIRE(rally::io::read_file(csv, text, error));
    fs::remove_all(dir);
    const std::string expected = "fecha,grabacion,archivo_perfil,nombre,modificado\n"
                                 "2026-12-14 18:30:05,20261214-183005.rrec," +
                                 set.profiles[0].file + "," + set.profiles[0].name +
                                 ",no\n"
                                 "2026-12-14 18:30:05,20261214-183100.rrec," +
                                 set.profiles[7].file + ",\"con, coma y \"\"comillas\"\"\",si\n";
    CHECK(text == expected);
}

TEST_CASE("profiles: ajustes.txt keeps the base values of the six keys a profile sets") {
    const ProfileSet set = load_all();
    // Los del arranque, distintos de lo que fijan los perfiles en los seis campos (los perfiles:
    // secuencial, control bajo o no/alto, suspensión media, sin ABS, sensibilidad 60), para que
    // el test mida que se guarda la base y no lo del perfil.
    PlayerSettings base;
    base.sequential = false;
    base.traction = rally::sim::TractionControl::High;
    base.suspension = rally::sim::SuspensionSetting::Hard;
    base.steer_sensitivity_pct = 80;
    base.steer_assist = false;
    base.abs = true;
    PlayState state = default_state();
    state.settings = base;
    for (std::size_t step = 0; step <= set.profiles.size(); ++step) {
        apply_ok(set.profiles[step % set.profiles.size()], state);
        state.settings.seat.up = 3 + static_cast<int>(step); // lo que un perfil no toca
        state.settings.volume_pct = 40;
        state.settings.head_motion = false;
        state.settings.steer_device = SteerDevice::Mouse;
        const PlayerSettings saved = settings_for_saving(state.settings, base);
        CHECK(saved.steer_assist == base.steer_assist);
        CHECK(saved.sequential == base.sequential);
        CHECK(saved.abs == base.abs);
        CHECK(saved.traction == base.traction);
        CHECK(saved.suspension == base.suspension);
        CHECK(saved.steer_sensitivity_pct == base.steer_sensitivity_pct);
        CHECK(saved.seat.up == state.settings.seat.up);
        CHECK(saved.volume_pct == 40);
        CHECK_FALSE(saved.head_motion);
        CHECK(saved.steer_device == SteerDevice::Mouse);
    }
}

TEST_CASE("profiles: the banner wraps the text by words and never cuts it at 1280x720 and "
          "1920x1080") {
    const ProfileSet set = load_all();
    for (const auto& size : {std::pair{1280, 720}, std::pair{1920, 1080}}) {
        const ScreenLayout layout = layout_screen(size.first, size.second);
        const UiRect& r = layout.rect(Layer::Profile);
        const int width = r.w - 2 * layout.m.padding;
        CHECK(r.w > 0);
        CHECK(r.y >= 0);
        CHECK(r.bottom() <= layout.rect(Layer::Messages).y);
        for (const Profile& profile : set.profiles) {
            INFO(size.first, "x", size.second, " ", profile.file);
            CHECK(in_default_font(profile.name));
            CHECK(in_default_font(profile.look));
            const std::vector<std::string> lines =
                wrap_text(profile.look, layout.m.big_font, width, kProfileBannerLines - 1);
            REQUIRE_FALSE(lines.empty());
            std::string joined;
            for (const std::string& line : lines) {
                CHECK(text_width(line, layout.m.big_font) <= width);
                const bool dots = line.size() >= 3 && line.substr(line.size() - 3) == "...";
                CHECK_FALSE(dots);
                joined += (joined.empty() ? "" : " ") + line;
            }
            CHECK(joined == profile.look);
            CHECK(text_width(profile_label(0, 15, profile, true, false), layout.m.big_font) <=
                  width);
        }
    }
    // Lo que no cabe acaba en «...», y una palabra más larga que la línea se parte.
    const std::vector<std::string> cut = wrap_text("uno dos tres cuatro cinco seis siete ocho", 20,
                                                   text_width("uno dos tres", 20), 2);
    REQUIRE(cut.size() == 2);
    CHECK(cut[1].substr(cut[1].size() - 3) == "...");
}
