#pragma once

#include "platform/keys.h"

#include <cstdint>

namespace rally::platform {

// Perfiles de prueba (platform/profile, rally.exe --perfiles <carpeta>): pasar al perfil siguiente
// o al anterior. Su tabla entra en la de platform/key_tables (ayuda y docs/teclas.md).
enum class ProfileAction : std::uint8_t {
    Previous,
    Next,
    Count,
};

extern const KeyTable kProfileKeys;

constexpr ActionRef action(ProfileAction a) {
    return {&kProfileKeys, static_cast<std::uint8_t>(a)};
}

} // namespace rally::platform
