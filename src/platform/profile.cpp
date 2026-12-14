#include "platform/profile.h"

#include "io/atomic_file.h"
#include "io/recording.h"
#include "platform/data_path.h"
#include "platform/key_effects.h"
#include "sim/car_data.h"

#include <algorithm>
#include <charconv>
#include <filesystem>
#include <system_error>
#include <utility>

namespace rally::platform {

namespace {

std::string fail_at(const std::string& file, int line, const std::string& message) {
    return file + ", línea " + std::to_string(line) + ": " + message;
}

// «si» / «no».
bool parse_yes_no(std::string_view v, bool& out) {
    if (v == "si") {
        out = true;
        return true;
    }
    if (v == "no") {
        out = false;
        return true;
    }
    return false;
}

template <typename T, std::size_t N>
bool parse_word(std::string_view v, const std::string_view (&words)[N], T& out) {
    for (std::size_t i = 0; i < N; ++i) {
        if (v == words[i]) {
            out = static_cast<T>(i);
            return true;
        }
    }
    return false;
}

constexpr std::string_view kYesNo = "si o no";

} // namespace

bool parse_profile(std::string_view text, const std::string& file, Profile& profile,
                   std::string& error) {
    profile = Profile{};
    profile.file = file;
    error.clear();
    if (text.size() >= 3 && text.substr(0, 3) == "\xEF\xBB\xBF") {
        text.remove_prefix(3);
    }
    // Primera línea de cada clave, para repetidas y para las exigencias del mundo.
    std::vector<std::pair<std::string, int>> seen;
    int world_dependent_line = 0; // primera clave que exige tramo
    int zone_dependent_line = 0;  // primera clave que exige zona
    std::string world_dep_key;
    std::string zone_dep_key;
    bool has_name = false;
    int line_no = 0;
    std::size_t pos = 0;
    while (pos <= text.size()) {
        std::size_t end = text.find('\n', pos);
        if (end == std::string_view::npos) {
            end = text.size();
        }
        std::string_view line = text.substr(pos, end - pos);
        pos = end + 1;
        ++line_no;
        if (const std::size_t hash = line.find('#'); hash != std::string_view::npos) {
            line = line.substr(0, hash);
        }
        line = trim_text(line);
        if (line.empty()) {
            continue;
        }
        const std::size_t eq = line.find('=');
        if (eq == std::string_view::npos) {
            error = fail_at(file, line_no, "falta '=' en '" + std::string(line) + "'");
            return false;
        }
        const std::string key(trim_text(line.substr(0, eq)));
        const std::string_view value = trim_text(line.substr(eq + 1));
        for (const auto& s : seen) {
            if (s.first == key) {
                error = fail_at(file, line_no,
                                "clave repetida '" + key + "' (la primera, en la línea " +
                                    std::to_string(s.second) + ")");
                return false;
            }
        }
        seen.emplace_back(key, line_no);
        const auto bad = [&](std::string_view expected) {
            error = fail_at(file, line_no,
                            key + ": valor '" + std::string(value) + "' no válido (" +
                                std::string(expected) + ")");
            return false;
        };
        bool yes = false;
        if (key == "nombre") {
            if (value.empty()) {
                return bad("texto no vacío");
            }
            profile.name = std::string(value);
            has_name = true;
        } else if (key == "mirar") {
            profile.look = std::string(value);
        } else if (key == "coche") {
            if (value.empty()) {
                return bad("ruta de un .car");
            }
            profile.car_path = std::string(value);
        } else if (key == "mundo") {
            constexpr std::string_view kWords[] = {"zona", "tramo", "recinto"};
            int index = 0;
            if (!parse_word(value, kWords, index)) {
                return bad("zona, tramo o recinto");
            }
            profile.world = index == 0   ? WorldKind::Zone
                            : index == 1 ? WorldKind::Stage
                                         : WorldKind::Arena;
        } else if (key == "tramo") {
            if (value.empty()) {
                return bad("ruta de un .stage");
            }
            profile.stage_path = std::string(value);
            world_dependent_line = world_dependent_line == 0 ? line_no : world_dependent_line;
            world_dep_key = world_dep_key.empty() ? key : world_dep_key;
        } else if (key == "irregularidad") {
            if (!parse_yes_no(value, yes)) {
                return bad(kYesNo);
            }
            profile.irregular = yes;
            world_dependent_line = world_dependent_line == 0 ? line_no : world_dependent_line;
            world_dep_key = world_dep_key.empty() ? key : world_dep_key;
        } else if (key == "bot_copiloto") {
            if (!parse_yes_no(value, yes)) {
                return bad(kYesNo);
            }
            profile.bot = yes;
            world_dependent_line = world_dependent_line == 0 ? line_no : world_dependent_line;
            world_dep_key = world_dep_key.empty() ? key : world_dep_key;
        } else if (key == "carretera") {
            if (value == "grava") {
                profile.road = sim::Surface::Gravel;
            } else if (value == "asfalto") {
                profile.road = sim::Surface::Asphalt;
            } else {
                return bad("grava o asfalto");
            }
            zone_dependent_line = zone_dependent_line == 0 ? line_no : zone_dependent_line;
            zone_dep_key = zone_dep_key.empty() ? key : zone_dep_key;
        } else if (key == "salida") {
            if (value == "recta") {
                profile.road_start = false;
            } else if (value == "carretera") {
                profile.road_start = true;
            } else {
                return bad("recta o carretera");
            }
            zone_dependent_line = zone_dependent_line == 0 ? line_no : zone_dependent_line;
            zone_dep_key = zone_dep_key.empty() ? key : zone_dep_key;
        } else if (key == "abs") {
            if (!parse_yes_no(value, yes)) {
                return bad(kYesNo);
            }
            profile.abs = yes;
        } else if (key == "control_traccion") {
            // Los nombres de la lista de ajustes.txt (traction_name).
            bool found = false;
            for (int i = 0; i < 3 && !found; ++i) {
                const auto candidate = static_cast<sim::TractionControl>(i);
                if (value == traction_name(candidate)) {
                    profile.traction = candidate;
                    found = true;
                }
            }
            if (!found) {
                return bad("no, bajo o alto");
            }
        } else if (key == "suspension") {
            bool found = false;
            for (int i = 0; i < 3 && !found; ++i) {
                const auto candidate = static_cast<sim::SuspensionSetting>(i);
                if (value == suspension_name(candidate)) {
                    profile.suspension = candidate;
                    found = true;
                }
            }
            if (!found) {
                return bad("blanda, media o dura");
            }
        } else if (key == "caja") {
            if (value == "automatica") {
                profile.sequential = false;
            } else if (value == "secuencial") {
                profile.sequential = true;
            } else {
                return bad("automatica o secuencial");
            }
        } else if (key == "ayuda_direccion") {
            if (!parse_yes_no(value, yes)) {
                return bad(kYesNo);
            }
            profile.steer_assist = yes;
        } else if (key == "sensibilidad") {
            int number = 0;
            const std::from_chars_result parsed =
                std::from_chars(value.data(), value.data() + value.size(), number);
            if (parsed.ec != std::errc{} || parsed.ptr != value.data() + value.size() ||
                number < kSteerSensitivityMinPct || number > kSteerSensitivityMaxPct ||
                number % kSteerSensitivityStepPct != 0) {
                return bad("múltiplo de 10 entre 50 y 150");
            }
            profile.sensitivity_pct = number;
        } else {
            error = fail_at(file, line_no, "clave desconocida '" + key + "'");
            return false;
        }
    }
    if (!has_name) {
        error = file + ": falta la clave 'nombre'";
        return false;
    }
    if (world_dependent_line != 0 && profile.world != WorldKind::Stage) {
        error = fail_at(file, world_dependent_line, world_dep_key + " exige mundo = tramo");
        return false;
    }
    if (zone_dependent_line != 0 && profile.world != WorldKind::Zone) {
        error = fail_at(file, zone_dependent_line, zone_dep_key + " exige mundo = zona");
        return false;
    }
    return true;
}

namespace {

// Resuelve una ruta como --tramo y comprueba que existe. `what`: la clave, para el error.
bool resolve_existing(const std::string& written, const std::string& exe_dir, const char* what,
                      std::string& resolved, std::string& error) {
    resolved = resolve_data_path(written, exe_dir);
    std::error_code ec;
    if (!std::filesystem::exists(utf8_path(resolved), ec)) {
        error = std::string(what) + ": " + missing_path_message(written, exe_dir);
        return false;
    }
    return true;
}

} // namespace

bool load_profiles(const std::string& folder_arg, const std::string& exe_dir, ProfileSet& set,
                   std::string& error) {
    set = ProfileSet{};
    error.clear();
    set.folder = resolve_data_path(folder_arg, exe_dir);
    std::error_code ec;
    const std::filesystem::path folder = utf8_path(set.folder);
    if (set.folder.empty() || !std::filesystem::is_directory(folder, ec)) {
        error = "la carpeta de perfiles: " + missing_path_message(folder_arg, exe_dir);
        return false;
    }
    std::vector<std::pair<std::string, std::filesystem::path>> files;
    for (std::filesystem::directory_iterator it(folder, ec), last; !ec && it != last;
         it.increment(ec)) {
        std::error_code entry_ec;
        if (!it->is_regular_file(entry_ec)) {
            continue;
        }
        std::u8string ext = it->path().extension().u8string();
        std::transform(ext.begin(), ext.end(), ext.begin(), [](char8_t c) {
            return static_cast<char8_t>(c >= u8'A' && c <= u8'Z' ? c - u8'A' + u8'a' : c);
        });
        if (ext != u8".txt") {
            continue;
        }
        const std::u8string name = it->path().filename().u8string();
        files.emplace_back(std::string(name.begin(), name.end()), it->path());
    }
    if (files.empty()) {
        error = "no hay perfiles (*.txt) en " + set.folder;
        return false;
    }
    std::sort(files.begin(), files.end(),
              [](const auto& a, const auto& b) { return a.first < b.first; });
    for (const auto& [name, path] : files) {
        Profile profile;
        std::string bytes;
        std::string file_error;
        const std::u8string full = path.u8string();
        if (!io::read_file(std::string(full.begin(), full.end()), bytes, file_error)) {
            profile.file = name;
            profile.name = name;
            profile.error = name + ": " + file_error;
        } else if (!parse_profile(bytes, name, profile, file_error)) {
            profile.error = file_error;
            if (profile.name.empty()) {
                profile.name = name;
            }
        } else {
            std::string path_error;
            if (profile.car_path) {
                if (!resolve_existing(*profile.car_path, exe_dir, "coche", profile.resolved_car,
                                      path_error)) {
                    profile.error = name + ", " + path_error;
                } else {
                    std::string car_bytes;
                    std::string read_error;
                    if (!io::read_file(profile.resolved_car, car_bytes, read_error)) {
                        profile.error = name + ", coche: " + read_error;
                    } else if (const sim::CarParseResult car =
                                   sim::parse_car(car_bytes, sim::CarKeys::Full);
                               !car.ok) {
                        profile.error = name + ", coche: " + car.error;
                    }
                }
            }
            if (profile.error.empty() && profile.stage_path &&
                !resolve_existing(*profile.stage_path, exe_dir, "tramo", profile.resolved_stage,
                                  path_error)) {
                profile.error = name + ", " + path_error;
            }
        }
        set.profiles.push_back(std::move(profile));
    }
    return true;
}

ProfileApplied apply_profile(const Profile& profile, PlayState& state,
                             const std::string& exe_dir) {
    std::string error;
    const auto fail = [&error]() {
        ProfileApplied out;
        out.error = error;
        return out;
    };
    if (!profile.error.empty()) {
        error = profile.error;
        return fail();
    }
    PlayState next = state;
    if (profile.car_path) {
        std::string text;
        std::string read_error;
        if (!io::read_file(profile.resolved_car, text, read_error)) {
            error = profile.file + ", coche: " + read_error;
            return fail();
        }
        const sim::CarParseResult parsed = sim::parse_car(text, sim::CarKeys::Full);
        if (!parsed.ok) {
            error = profile.file + ", coche: " + parsed.error;
            return fail();
        }
        next.car_path = profile.resolved_car;
        next.car_text = std::move(text);
        next.car = parsed.car;
    }
    if (profile.world) {
        if (*profile.world == WorldKind::Stage) {
            const std::string chosen =
                profile.stage_path ? profile.resolved_stage : next.stage.path;
            const StageFile file = load_stage_file(chosen, exe_dir);
            if (!file.error.empty() || file.path.empty()) {
                error = profile.file + ", tramo: " +
                        (file.path.empty() ? std::string("no se encuentra el tramo") : file.error);
                return fail();
            }
            std::string stage_error;
            if (!next.stage.set_text(file.text, stage_error)) {
                error = profile.file + ", tramo: " + stage_error;
                return fail();
            }
            next.stage.path = file.path;
            next.mode.blind = false;
        }
        next.mode.set_kind(*profile.world);
    }
    if (profile.irregular && next.stage.has_irregularity() &&
        next.stage.flat == *profile.irregular) {
        // «con» = no plano. Mismo efecto que U: solo cambia si el tramo tiene la sección.
        std::string flat_error;
        if (!next.stage.set_flat(!*profile.irregular, flat_error)) {
            error = profile.file + ", tramo: " + flat_error;
            return fail();
        }
    }
    if (profile.road) {
        next.mode.road_surface = *profile.road;
    }
    if (profile.road_start) {
        next.mode.road_start = *profile.road_start;
    }
    if (profile.abs) {
        next.settings.abs = *profile.abs;
    }
    if (profile.traction) {
        next.settings.traction = *profile.traction;
    }
    if (profile.suspension) {
        next.settings.suspension = *profile.suspension;
    }
    if (profile.sequential) {
        next.settings.sequential = *profile.sequential;
    }
    if (profile.steer_assist) {
        next.settings.steer_assist = *profile.steer_assist;
    }
    if (profile.sensitivity_pct) {
        next.settings.steer_sensitivity_pct = *profile.sensitivity_pct;
    }
    if (profile.bot) {
        next.bot = *profile.bot;
    }
    state = std::move(next);
    ProfileApplied done;
    done.ok = true;
    done.rebuild = Rebuild::Describe;
    return done;
}

ProfileSnapshot take_snapshot(const PlayerSettings& settings, const WorldMode& mode,
                              const StageSelection& stage, const std::string& car_path,
                              bool bot) {
    ProfileSnapshot snapshot;
    snapshot.settings = settings_for_saving(PlayerSettings{}, settings); // los seis, sin el resto
    snapshot.kind = mode.kind();
    snapshot.blind_surface = mode.blind_surface;
    snapshot.road_surface = mode.road_surface;
    snapshot.road_start = mode.road_start;
    snapshot.far_from_origin = mode.far_from_origin;
    snapshot.stage_path = stage.path;
    snapshot.stage_flat = stage.flat;
    snapshot.car_path = car_path;
    snapshot.bot = bot;
    return snapshot;
}

bool profile_matches(const Profile& profile, const PlayState& state) {
    return profile_matches(profile, state.settings, state.mode, state.stage, state.car_path,
                           state.bot);
}

bool profile_matches(const Profile& profile, const PlayerSettings& settings, const WorldMode& mode,
                     const StageSelection& stage, const std::string& car_path, bool bot) {
    if (profile.car_path && car_path != profile.resolved_car) {
        return false;
    }
    if (profile.world && mode.kind() != *profile.world) {
        return false;
    }
    if (profile.stage_path && stage.path != profile.resolved_stage) {
        return false;
    }
    if (profile.irregular && stage.has_irregularity() &&
        stage.flat == *profile.irregular) {
        return false;
    }
    if (profile.road && mode.road_surface != *profile.road) {
        return false;
    }
    if (profile.road_start && mode.road_start != *profile.road_start) {
        return false;
    }
    if ((profile.abs && settings.abs != *profile.abs) ||
        (profile.traction && settings.traction != *profile.traction) ||
        (profile.suspension && settings.suspension != *profile.suspension) ||
        (profile.sequential && settings.sequential != *profile.sequential) ||
        (profile.steer_assist && settings.steer_assist != *profile.steer_assist) ||
        (profile.sensitivity_pct &&
         settings.steer_sensitivity_pct != *profile.sensitivity_pct)) {
        return false;
    }
    return !profile.bot || bot == *profile.bot;
}

PlayerSettings settings_for_saving(const PlayerSettings& current, const PlayerSettings& base) {
    PlayerSettings out = current;
    out.steer_assist = base.steer_assist;
    out.sequential = base.sequential;
    out.abs = base.abs;
    out.traction = base.traction;
    out.suspension = base.suspension;
    out.steer_sensitivity_pct = base.steer_sensitivity_pct;
    return out;
}

int next_profile_index(int index, int count, int dir) {
    if (count <= 0) {
        return 0;
    }
    return ((index + (dir < 0 ? -1 : 1)) % count + count) % count;
}

std::string profile_label(int index, int count, const Profile& profile, bool modified,
                          bool config_hidden) {
    std::string out = "Perfil " + std::to_string(index + 1) + "/" + std::to_string(count);
    if (!config_hidden) {
        out += ": " + profile.name;
    }
    if (modified) {
        out += " *";
    }
    return out;
}

std::string profile_csv_header() { return "fecha,grabacion,archivo_perfil,nombre,modificado\n"; }

namespace {

std::string csv_field(const std::string& value) {
    if (value.find_first_of(",\"\n\r") == std::string::npos) {
        return value;
    }
    std::string out = "\"";
    for (const char c : value) {
        out += c;
        if (c == '"') {
            out += '"';
        }
    }
    return out + "\"";
}

} // namespace

bool should_log_row(bool recording_written, const RecordingTag& tag) {
    return recording_written && tag.valid;
}

std::string profile_csv_row(const RecordingTag& tag, const std::string& recording_name) {
    return csv_field(tag.stamp) + "," + csv_field(recording_name) + "," +
           csv_field(tag.profile_file) + "," + csv_field(tag.profile_name) + "," +
           (tag.modified ? "si" : "no") + "\n";
}

bool append_profile_row(const std::string& csv_path, const RecordingTag& tag,
                        const std::string& recording_name, std::string& error) {
    std::string content;
    std::error_code ec;
    if (std::filesystem::exists(utf8_path(csv_path), ec)) {
        if (!io::read_file(csv_path, content, error)) {
            return false;
        }
    }
    if (content.empty()) {
        content = profile_csv_header();
    }
    content += profile_csv_row(tag, recording_name);
    std::filesystem::create_directories(utf8_path(csv_path).parent_path(), ec);
    // Atómica: si la escritura falla a medias, el archivo queda como estaba (Lucas lo abre con Excel).
    return io::write_file_atomic(utf8_path(csv_path), content, error);
}

} // namespace rally::platform
