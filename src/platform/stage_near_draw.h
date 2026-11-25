#pragma once

#include "platform/camera_space.h"
#include "platform/stage_near_mesh.h"

#include <raylib.h>

namespace rally::platform {

// Shader de la malla cercana (tarea irregularidad-b-dibujo): como el de ClipShader (color por
// vértice, recorta lo que está a más de `radius` del ojo en planta), y además baja cada vértice lo
// que la parte B lo sube (el atributo `lift`, en texcoord.x) multiplicado por (1 − fade): entero
// hasta `fade_start` del ojo y nada en `radius`, donde la malla coincide con el núcleo. Necesita la
// ventana abierta.
class NearShader {
public:
    NearShader();
    ~NearShader();
    NearShader(const NearShader&) = delete;
    NearShader& operator=(const NearShader&) = delete;

    void draw(const Mesh& mesh, const Vec3d& origin, const Vec3d& eye);

private:
    Material material_{};
    int loc_radius_ = -1;
    int loc_fade_ = -1;
    int loc_eye_ = -1;
};

// Sube la malla cercana (posición, color y lift) a la GPU. Mesh vacía si no hay triángulos.
// `bytes` suma lo subido.
Mesh upload_near_mesh(const StageNearBuffers& buffers, std::size_t& bytes);

} // namespace rally::platform
