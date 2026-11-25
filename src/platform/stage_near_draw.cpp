#include "platform/stage_near_draw.h"

#include <raymath.h>

#include <cstring>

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

Mesh upload_near_mesh(const StageNearBuffers& buffers, std::size_t& bytes) {
    Mesh mesh{};
    const std::size_t count = buffers.mesh.vertex_count();
    if (count == 0) {
        return mesh;
    }
    mesh.vertexCount = static_cast<int>(count);
    mesh.triangleCount = static_cast<int>(count / 3);
    mesh.vertices = static_cast<float*>(MemAlloc(static_cast<unsigned int>(count * 12)));
    mesh.colors = static_cast<unsigned char*>(MemAlloc(static_cast<unsigned int>(count * 4)));
    mesh.texcoords = static_cast<float*>(MemAlloc(static_cast<unsigned int>(count * 8)));
    std::memcpy(mesh.vertices, buffers.mesh.positions.data(), count * 12);
    std::memcpy(mesh.colors, buffers.mesh.colors.data(), count * 4);
    for (std::size_t i = 0; i < count; ++i) {
        mesh.texcoords[2 * i] = buffers.lift[i];
        mesh.texcoords[2 * i + 1] = 0.0f;
    }
    bytes += count * 24;
    UploadMesh(&mesh, false);
    return mesh;
}

} // namespace rally::platform
