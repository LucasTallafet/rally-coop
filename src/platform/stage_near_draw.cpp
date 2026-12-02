#include "platform/stage_near_draw.h"

#include <raymath.h>

#include <vector>

namespace rally::platform {

namespace {

constexpr const char* kVertexShader = R"(#version 330
in vec3 vertexPosition;
in vec2 vertexTexCoord;
in vec4 vertexColor;
uniform mat4 mvp;
uniform mat4 matModel;
uniform vec2 eye;
uniform float radius;
uniform float fadeStart;
out vec4 fragColor;
out vec2 fragXZ;
void main() {
    vec4 world = matModel * vec4(vertexPosition, 1.0);
    float t = clamp((radius - length(world.xz - eye)) / (radius - fadeStart), 0.0, 1.0);
    float fade = t * t * (3.0 - 2.0 * t);
    vec3 p = vertexPosition;
    p.y -= vertexTexCoord.x * (1.0 - fade);
    fragColor = vertexColor;
    fragXZ = world.xz;
    gl_Position = mvp * vec4(p, 1.0);
}
)";

constexpr const char* kFragmentShader = R"(#version 330
in vec4 fragColor;
in vec2 fragXZ;
uniform float radius;
uniform vec2 eye;
out vec4 finalColor;
void main() {
    if (length(fragXZ - eye) > radius) discard;
    finalColor = fragColor;
}
)";

} // namespace

NearShader::NearShader() {
    const Shader shader = LoadShaderFromMemory(kVertexShader, kFragmentShader);
    loc_radius_ = GetShaderLocation(shader, "radius");
    loc_fade_ = GetShaderLocation(shader, "fadeStart");
    loc_eye_ = GetShaderLocation(shader, "eye");
    material_ = LoadMaterialDefault();
    material_.shader = shader;
}

NearShader::~NearShader() { UnloadMaterial(material_); }

void NearShader::draw(const Mesh& mesh, const Vec3d& origin, const Vec3d& eye) {
    const Vec3f eye_rel = relative_to_camera(eye, origin);
    const float eye_xz[2] = {eye_rel.x, eye_rel.z};
    const auto radius = static_cast<float>(kNearRadius);
    const auto fade = static_cast<float>(kNearFadeStart);
    SetShaderValue(material_.shader, loc_radius_, &radius, SHADER_UNIFORM_FLOAT);
    SetShaderValue(material_.shader, loc_fade_, &fade, SHADER_UNIFORM_FLOAT);
    SetShaderValue(material_.shader, loc_eye_, eye_xz, SHADER_UNIFORM_VEC2);
    const Vec3f shift = relative_to_camera(Vec3d{}, origin);
    DrawMesh(mesh, material_, MatrixTranslate(shift.x, shift.y, shift.z));
}

void upload_without_cpu_copy(Mesh& mesh, const float* positions, const unsigned char* colors,
                             const float* texcoords) {
    // UploadMesh solo lee (glBufferData copia antes de volver). Sin ninguna salida entre apuntar y
    // soltar: los búferes se reutilizan y UnloadMesh liberaría memoria ajena.
    mesh.vertices = const_cast<float*>(positions);
    mesh.colors = const_cast<unsigned char*>(colors);
    mesh.texcoords = const_cast<float*>(texcoords);
    UploadMesh(&mesh, false);
    mesh.vertices = nullptr;
    mesh.colors = nullptr;
    mesh.texcoords = nullptr;
}

Mesh upload_near_mesh(const StageNearBuffers& buffers, std::size_t& bytes) {
    Mesh mesh{};
    const std::size_t count = buffers.mesh.vertex_count();
    if (count == 0) {
        return mesh;
    }
    mesh.vertexCount = static_cast<int>(count);
    mesh.triangleCount = static_cast<int>(count / 3);
    std::vector<float> texcoords(count * 2, 0.0f);
    for (std::size_t i = 0; i < count; ++i) {
        texcoords[2 * i] = buffers.lift[i];
    }
    bytes += count * 24;
    upload_without_cpu_copy(mesh, buffers.mesh.positions.data(), buffers.mesh.colors.data(),
                            texcoords.data());
    return mesh;
}

} // namespace rally::platform
