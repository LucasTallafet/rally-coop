#include "platform/key_effects.h"

#include "io/recording.h"
#include "platform/data_path.h"

#include <utility>

namespace rally::platform {

void toggle_steer_assist(PlayerSettings& settings) {
    settings.steer_assist = !settings.steer_assist;
}

void toggle_gearbox(PlayerSettings& settings) { settings.sequential = !settings.sequential; }

void toggle_abs(PlayerSettings& settings) { settings.abs = !settings.abs; }

void cycle_traction(PlayerSettings& settings) {
    settings.traction = next_traction(settings.traction);
}

void cycle_suspension(PlayerSettings& settings) {
    settings.suspension = next_suspension(settings.suspension);
}

void step_sensitivity(PlayerSettings& settings, int dir) {
    settings.steer_sensitivity_pct = next_sensitivity_pct(settings.steer_sensitivity_pct, dir);
}

void toggle_road_surface(WorldMode& mode) {
    mode.road_surface =
        mode.road_surface == sim::Surface::Gravel ? sim::Surface::Asphalt : sim::Surface::Gravel;
    mode.road_start = true;
}

void toggle_zone_start(WorldMode& mode) { mode.road_start = !mode.road_start; }

StageFile load_stage_file(const std::string& chosen, const std::string& exe_dir) {
    StageFile file;
    if (chosen.empty()) {
        // El de por defecto: lazadas_irregular si existe (lote 7: para comparar con la tecla U), y
        // si no, lazadas. `--tramo` manda: ya trae su ruta.
        file.path = find_upwards(exe_dir, "data/stages/lazadas_irregular.stage");
        if (file.path.empty()) {
            file.path = find_upwards(exe_dir, "data/stages/lazadas.stage");
        }
    } else {
        file.path = chosen;
    }
    std::string bytes;
    if (!file.path.empty() && io::read_file(file.path, bytes, file.error)) {
        file.text = std::move(bytes);
    }
    return file;
}

WorldStep advance_world_kind(WorldMode& mode, StageSelection& stage, const StageFile& file) {
    const WorldStep step = step_world_kind(mode.kind(), stage, file);
    if (step.changed) {
        mode.set_kind(step.kind);
        mode.blind = mode.blind && !step.clear_blind;
    }
    return step;
}

} // namespace rally::platform
