#pragma once

#include "game/notes.h"

#include <array>
#include <cstdint>
#include <span>

namespace rally::platform {

// Los iconos de las marcas de una nota (docs/01 §5.4, lote 8): tres modificadores y ocho peligros,
// una sola geometría pura que comparten el panel del salpicadero (platform/panel_geometry) y las
// ruedas del copiloto (platform/dials_draw). Sin raylib. Planos y dibujados con triángulos: nada de
// fuentes ni emojis (estilo low-poly). El color nunca va solo: cada marca tiene su silueta.
//
// Coordenadas: caja unidad de −0,5 a 0,5, x a la derecha, y arriba. Todos los triángulos van en
// sentido antihorario (área con signo > 0) con y hacia arriba; quien dibuje con y hacia abajo
// (píxeles) recalcula el sentido que pida su API.

enum class IconRole : std::uint8_t {
    Body, // el cuerpo del icono (color de modificador o de peligro)
    Ink,  // el detalle encima (la «!» del cuidado), en tinta oscura sobre el cuerpo
};

struct IconTri {
    std::array<float, 2> a{};
    std::array<float, 2> b{};
    std::array<float, 2> c{};
    IconRole role = IconRole::Body;
};

// Los triángulos del icono de una marca. Vive tanto como el programa.
std::span<const IconTri> mark_icon_tris(game::NoteMark mark);

// Área con signo de un triángulo (> 0: antihorario con y hacia arriba).
float icon_signed_area(const IconTri& tri);

} // namespace rally::platform
