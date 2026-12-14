#pragma once

#include "platform/player_settings.h"
#include "platform/stage_mode.h"
#include "platform/world_mode.h"

#include <string>

namespace rally::platform {

// Lo que hacen las teclas sobre el estado del juego, sin raylib. Los manejadores de las teclas
// (demo_world, demo_zone_modes) las llaman; los perfiles de prueba y sus tests, también: así un
// perfil deja el juego igual que si se hubieran pulsado sus teclas, y el test no reescribe nada.
// Cada una cambia solo el estado; el mensaje en pantalla, el guardado de ajustes.txt y la
// reconstrucción del mundo los pone quien la llama.

// F6, F2, 1, 2, 3 y 4 / 5 (dir -1 / +1).
void toggle_steer_assist(PlayerSettings& settings);
void toggle_gearbox(PlayerSettings& settings);
void toggle_abs(PlayerSettings& settings);
void cycle_traction(PlayerSettings& settings);
void cycle_suspension(PlayerSettings& settings);
void step_sensitivity(PlayerSettings& settings, int dir);

// U en la zona: grava ↔ asfalto, y el coche sale en la carretera (road_start = true).
void toggle_road_surface(WorldMode& mode);
// Y: la salida en la recta ↔ en la carretera de prueba.
void toggle_zone_start(WorldMode& mode);

// El archivo que lee K al entrar en el tramo: `chosen` (el de --tramo o el ya elegido) o, si está
// vacío, data/stages/lazadas_irregular.stage (o lazadas.stage) buscado desde `exe_dir` hacia
// arriba. `error` y `path` vacíos si no se encuentra ninguno.
StageFile load_stage_file(const std::string& chosen, const std::string& exe_dir);

// K: un paso del modo con el archivo ya leído (solo se mira si el siguiente modo es el tramo).
// Si cambia, deja el modo nuevo y quita el modo a ciegas al entrar en el tramo.
WorldStep advance_world_kind(WorldMode& mode, StageSelection& stage, const StageFile& file);

} // namespace rally::platform
