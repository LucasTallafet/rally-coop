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

// Sube `mesh` a la GPU sin guardar copia en RAM de sus vértices (tarea mallas-ram, lote 9): los
// arrays se leen de los búferes del que llama durante UploadMesh (3 floats, 4 bytes y, si no es
// nullptr, 2 floats por vértice; mesh.vertexCount vértices) y el Mesh vuelve con vertices, colors y
// texcoords a nullptr, así que UnloadMesh no los toca y nadie puede leerlos después: quien quiera
// la geometría parte de StageGround. mesh.indices, si lo hay, es el del que llama con MemAlloc y se
// queda en RAM: DrawMesh de raylib dibuja con índices si el puntero no es nullptr. Es el único
// sitio que apunta un Mesh a memoria que no es suya.
void upload_without_cpu_copy(Mesh& mesh, const float* positions, const unsigned char* colors,
                             const float* texcoords);

// Sube la malla cercana (posición, color y lift) a la GPU. Mesh vacía si no hay triángulos.
// `bytes` suma lo subido.
Mesh upload_near_mesh(const StageNearBuffers& buffers, std::size_t& bytes);

} // namespace rally::platform
