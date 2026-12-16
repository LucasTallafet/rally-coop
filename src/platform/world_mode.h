#pragma once

#include "platform/stage_mode.h"
#include "sim/surface.h"

#include <cstdint>

namespace rally::platform {

// Reconstrucción pedida por una parte: el compositor la hace una vez, tras las teclas.
enum class Rebuild : std::uint8_t {
    None,
    Reset,    // mundo nuevo con la descripción actual
    Describe, // describir otra vez (modo, superficies, ayudas) y mundo nuevo
};

// Qué mundo se describe. Lo escriben los modos de la zona (y las medidas, la línea de órdenes y los
// perfiles de prueba); lo leen el mundo (la descripción), la cámara, el conductor y la pantalla.
// Sin raylib: los efectos de las teclas y los perfiles se prueban sin ventana.
struct WorldMode {
    bool zone = true;                                        // K: la zona de pruebas
    bool stage = false;                                      // K: el tramo (lote 5); zone = false
    bool blind = false;                                      // M: modo a ciegas
    int blind_trial = 0;                                     // prueba en curso (0..14)
    sim::Surface blind_trial_surface = sim::Surface::Gravel; // la de esa prueba
    sim::Surface blind_surface = sim::Surface::Gravel;       // G: superficie de la pista ciega
    sim::Surface road_surface = sim::Surface::Gravel;        // U: calzada de la carretera
    bool road_start = false;      // Y: el coche sale en la carretera de prueba, no en la recta
    bool far_from_origin = false; // O: recinto a 20 km del origen en x y z
    bool hide_config = false;     // --hide-config
    // La configuración no se dice en pantalla: a ciegas o con --hide-config.
    bool config_hidden() const { return hide_config || blind; }
    // K recorre zona → tramo → recinto: ninguno de los dos bools (recinto), `zone` o `stage`.
    WorldKind kind() const {
        return stage ? WorldKind::Stage : zone ? WorldKind::Zone : WorldKind::Arena;
    }
    void set_kind(WorldKind k) {
        zone = k == WorldKind::Zone;
        stage = k == WorldKind::Stage;
    }
};

} // namespace rally::platform
