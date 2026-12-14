#include "platform/demo_profile_keys.h"

namespace rally::platform {

namespace {

constexpr std::uint8_t a(ProfileAction action) { return static_cast<std::uint8_t>(action); }

// Ni en el modo a ciegas (los nombres de los perfiles dicen la superficie y el coche).
constexpr std::uint8_t kProfileContexts = kContextZone | kContextArena | kContextStage;

constexpr KeyBinding kRows[] = {
    {a(ProfileAction::Previous),
     {chord(Key::Eight), {}},
     a(ProfileAction::Next),
     {chord(Key::Nine), {}},
     PadControl::None,
     kProfileContexts,
     KeyBlock::General,
     75,
     "Perfil de prueba: anterior / siguiente",
     "únicamente con rally.exe --perfiles <carpeta> (la carpeta se busca como --tramo): pasa al "
     "perfil "
     "anterior o al siguiente, en bucle, y aplica todo lo que fija: ajustes, mundo, coche y "
     "tramo, con una sola reconstrucción y una sola grabación; con el coche parado o en "
     "pausa; unos segundos en grande el nombre y qué mirar, y después el nombre fijo, con «*» si "
     "se ha cambiado algo a mano; cada grabación queda apuntada en grabaciones/perfiles.csv; lo "
     "que fija un perfil no se guarda en ajustes.txt",
     true},
};

} // namespace

const KeyTable kProfileKeys{"perfiles de prueba", kRows,
                            static_cast<std::uint8_t>(ProfileAction::Count)};

} // namespace rally::platform
