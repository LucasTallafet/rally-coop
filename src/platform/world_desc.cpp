#include "platform/world_desc.h"

#include "sim/demo_world.h"

namespace rally::platform {

sim::WorldDesc describe_world(const WorldMode& mode, const StageSelection& stage,
                              const sim::CarData& car, const PlayerSettings& settings) {
    sim::WorldDesc desc;
    if (mode.stage) {
        // El tramo elegido con K o --tramo (ya leído y validado): el coche parado 5 m antes de la
        // salida. Las ayudas se ponen abajo, como en la zona.
        desc = stage_world_desc(stage, car, {});
    } else if (mode.zone) {
        // A ciegas, cada prueba sale en la pista ciega; si no, al principio de la recta.
        // Y: al principio de la recta o en la salida de la carretera de prueba.
        desc = mode.blind
                   ? sim::zone_world(mode.blind_trial_surface, car, sim::ZoneStart::BlindTrack)
                   : sim::zone_world(mode.blind_surface, car,
                                     mode.road_start ? sim::ZoneStart::Road
                                                     : sim::ZoneStart::Straight,
                                     mode.road_surface);
    } else {
        desc = sim::demo_arena(mode.far_from_origin ? kFarOffset : 0.0, car);
    }
    // Las ayudas cambian la simulación: van en la descripción (y en la grabación).
    desc.aids = driver_aids(settings);
    return desc;
}

} // namespace rally::platform
