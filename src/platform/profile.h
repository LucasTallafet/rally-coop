#pragma once

#include "platform/player_settings.h"
#include "platform/stage_mode.h"
#include "platform/world_mode.h"
#include "sim/car_data.h"

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace rally::platform {

// Perfiles de prueba (lote 10, tarea perfiles-prueba). Un perfil es una configuración completa con
// nombre, escrita por el consultor para una prueba: un archivo `.txt` de `clave = valor` (como el
// .car y ajustes.txt; '#' empieza un comentario) en la carpeta que se pasa con
// `rally.exe --perfiles <carpeta>`. Lucas las recorre como páginas y cada grabación queda apuntada
// con su perfil en grabaciones/perfiles.csv. Sin raylib: se prueba sin ventana.
//
// Una clave que falta deja ese valor como esté. Una clave desconocida, repetida o un valor fuera
// de rango hace que el perfil no se aplique (se ve el error con su archivo y su línea).

// Un perfil leído. Los campos con valor son los que fija; el resto, no.
struct Profile {
    std::string file; // nombre del archivo, sin carpeta (UTF-8): 01-alabeo-nuevo.txt
    std::string name; // «nombre»
    std::string look; // «mirar»: qué tiene que mirar Lucas
    std::optional<std::string> car_path;   // «coche», tal como está escrito
    std::optional<WorldKind> world;        // «mundo»
    std::optional<std::string> stage_path; // «tramo», tal como está escrito
    std::optional<bool> irregular;         // «irregularidad»: true = con
    std::optional<sim::Surface> road;      // «carretera»
    std::optional<bool> road_start;        // «salida»: true = en la carretera
    std::optional<bool> abs;
    std::optional<sim::TractionControl> traction;
    std::optional<sim::SuspensionSetting> suspension;
    std::optional<bool> sequential;
    std::optional<bool> steer_assist;
    std::optional<int> sensitivity_pct;
    std::optional<bool> bot; // «bot_copiloto»
    // Las rutas ya resueltas (data_path::resolve_data_path al cargar). Vacías sin la clave.
    std::string resolved_car;
    std::string resolved_stage;
    // No vacío: el perfil no se puede aplicar (archivo y línea, o lo que falta).
    std::string error;
};

// Lee un perfil. false con `error` («archivo, línea N: …»); `profile` se rellena hasta donde llegó.
bool parse_profile(std::string_view text, const std::string& file, Profile& profile,
                   std::string& error);

// Los perfiles de una carpeta, por orden de nombre de archivo.
struct ProfileSet {
    std::string folder; // la carpeta ya resuelta (UTF-8)
    std::vector<Profile> profiles;
};

// Carga la carpeta `folder_arg`, resuelta como --tramo (resolve_data_path desde `exe_dir`; nunca
// desde la carpeta de un perfil). De cada perfil resuelve el coche y el tramo de la misma forma y
// comprueba que existen y que el coche se lee; el que falla queda con su `error`. false con
// `error` si la carpeta no existe o no tiene ningún .txt.
bool load_profiles(const std::string& folder_arg, const std::string& exe_dir, ProfileSet& set,
                   std::string& error);

// Lo que un perfil puede cambiar (y lo que las teclas cambian): una copia del estado del juego.
struct PlayState {
    PlayerSettings settings;
    WorldMode mode;
    StageSelection stage;
    std::string car_path; // la ruta ya resuelta: F5 relee este archivo
    std::string car_text;
    sim::CarData car;
    bool bot = false; // F: el copiloto bot de las notas
};

// Aplica el perfil al estado: todo o nada (lee y valida el coche y el tramo antes de tocar nada).
// Deja el coche en la salida del mundo elegido. Pide un solo Rebuild::Describe, aunque el mundo
// salga igual (cada grabación corresponde a un perfil); si falla, `ok` es falso, `rebuild` es None,
// `error` dice el archivo y la línea o la ruta, y `state` queda igual que estaba.
struct ProfileApplied {
    bool ok = false;
    Rebuild rebuild = Rebuild::None;
    std::string error;
};
ProfileApplied apply_profile(const Profile& profile, PlayState& state, const std::string& exe_dir);

// El estado justo después de aplicar un perfil, para el «*»: el indicador lo marca si el estado
// actual difiere (también por G, O o F8, que el perfil no fija). Se compara el estado, no las
// pulsaciones: pulsar 2 tres veces vuelve a lo mismo.
struct ProfileSnapshot {
    PlayerSettings settings; // solo cuentan los seis que fija un perfil
    WorldKind kind = WorldKind::Zone;
    sim::Surface blind_surface = sim::Surface::Gravel;
    sim::Surface road_surface = sim::Surface::Gravel;
    bool road_start = false;
    bool far_from_origin = false;
    std::string stage_path;
    bool stage_flat = false;
    std::string car_path;
    bool bot = false;
    bool operator==(const ProfileSnapshot&) const = default;
};
ProfileSnapshot take_snapshot(const PlayerSettings& settings, const WorldMode& mode,
                              const StageSelection& stage, const std::string& car_path, bool bot);

// ¿Tiene el estado lo que fija el perfil? (la parte del contrato que se prueba campo a campo).
bool profile_matches(const Profile& profile, const PlayerSettings& settings, const WorldMode& mode,
                     const StageSelection& stage, const std::string& car_path, bool bot);
bool profile_matches(const Profile& profile, const PlayState& state);

// Los ajustes que van a ajustes.txt cuando hay perfiles: los seis que fija un perfil (ayuda de
// dirección, caja, ABS, control de tracción, suspensión y sensibilidad) con los de `base` (los del
// arranque), y el resto (asiento, volumen, F7, F9...) con los actuales.
PlayerSettings settings_for_saving(const PlayerSettings& current, const PlayerSettings& base);

// El perfil siguiente (dir > 0) o el anterior (dir < 0), en bucle.
int next_profile_index(int index, int count, int dir);

// Lo que se enseña: «Perfil 3/15: turbo-normal», con «*» detrás si el estado se ha tocado a mano.
// Con `config_hidden` (--hide-config), sin el nombre: «Perfil 3/15».
std::string profile_label(int index, int count, const Profile& profile, bool modified,
                          bool config_hidden);

// El perfil activo y lo que lo acompaña (DemoContext::profiles).
struct ProfileRun {
    ProfileSet set;
    int index = 0;            // el perfil elegido con 8 / 9 (avanza aunque no se pueda aplicar)
    int applied_index = -1;   // el último aplicado de verdad (-1: ninguno)
    PlayerSettings base;      // ajustes.txt tal como se cargó al arrancar
    ProfileSnapshot snapshot; // el estado justo después de aplicar `applied_index`
    bool modified = false;    // el estado ya no es el del perfil (se recalcula en cada fotograma)
    std::int64_t banner_until_ns = 0; // hasta cuándo se ve el aviso grande
    bool active() const { return !set.profiles.empty(); }
    const Profile& selected() const { return set.profiles[static_cast<std::size_t>(index)]; }
    const Profile* applied() const {
        return applied_index < 0 ? nullptr : &set.profiles[static_cast<std::size_t>(applied_index)];
    }
};

// El perfil con el que empieza una grabación (RecordingSession::start).
struct RecordingTag {
    bool valid = false;
    std::string stamp;        // «2026-12-14 18:30:05»
    std::string profile_file; // 01-alabeo-nuevo.txt
    std::string profile_name;
    bool modified = false;
};

// Un campo de CSV: entre comillas (con las comillas duplicadas) si lleva comas, comillas o saltos
// de línea.
std::string csv_field(const std::string& value);

// perfiles.csv: cabecera y una fila por grabación escrita (campos con comas o comillas, entre
// comillas).
std::string profile_csv_header();
// ¿Se escribe la fila de una grabación? Solo si el .rrec se escribió (tiene pasos) y empezó con un
// perfil aplicado.
bool should_log_row(bool recording_written, const RecordingTag& tag);
std::string profile_csv_row(const RecordingTag& tag, const std::string& recording_name);
// Añade la fila a `csv_path` (UTF-8); crea el archivo y su carpeta la primera vez.
bool append_profile_row(const std::string& csv_path, const RecordingTag& tag,
                        const std::string& recording_name, std::string& error);

} // namespace rally::platform
