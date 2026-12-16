#pragma once

#include "platform/player_settings.h"
#include "platform/world_mode.h"
#include "sim/car_data.h"
#include "sim/sim_world.h"

namespace rally::platform {

// O: el recinto se construye a esta distancia del origen en x y z.
inline constexpr double kFarOffset = 20000.0;

// La descripción del mundo según el modo y los ajustes (sin ctx, sin raylib): la que construye la
// demo (DemoWorld::describe) y la que va en la cabecera de la grabación. Las ayudas del jugador
// (dirección, caja, ABS, control de tracción y suspensión) van dentro.
sim::WorldDesc describe_world(const WorldMode& mode, const StageSelection& stage,
                              const sim::CarData& car, const PlayerSettings& settings);

} // namespace rally::platform
