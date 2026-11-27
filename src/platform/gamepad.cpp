#include "platform/gamepad.h"

#include "platform/demo_camera_keys.h"
#include "platform/drive_keys.h"
#include "platform/keys.h"
#include "platform/pad_controls.h"

#include <SDL3/SDL_gamepad.h>
#include <SDL3/SDL_hints.h>
#include <SDL3/SDL_stdinc.h>

#include <algorithm>
#include <string>

namespace rally::platform {

namespace {

// Los mandos que SDL lista y se ordenan para repartir los papeles.
constexpr int kMaxListed = 16;

// Los índices de platform/pad_controls son los de SDL.
static_assert(kPadButtonCount == static_cast<int>(SDL_GAMEPAD_BUTTON_COUNT));
static_assert(kPadAxisCount == static_cast<int>(SDL_GAMEPAD_AXIS_COUNT));
static_assert(kPadSouth == static_cast<int>(SDL_GAMEPAD_BUTTON_SOUTH) &&
              kPadEast == static_cast<int>(SDL_GAMEPAD_BUTTON_EAST) &&
              kPadWest == static_cast<int>(SDL_GAMEPAD_BUTTON_WEST) &&
              kPadNorth == static_cast<int>(SDL_GAMEPAD_BUTTON_NORTH) &&
              kPadBack == static_cast<int>(SDL_GAMEPAD_BUTTON_BACK) &&
              kPadGuide == static_cast<int>(SDL_GAMEPAD_BUTTON_GUIDE) &&
              kPadStart == static_cast<int>(SDL_GAMEPAD_BUTTON_START) &&
              kPadLeftStick == static_cast<int>(SDL_GAMEPAD_BUTTON_LEFT_STICK) &&
              kPadRightStick == static_cast<int>(SDL_GAMEPAD_BUTTON_RIGHT_STICK) &&
              kPadLeftShoulder == static_cast<int>(SDL_GAMEPAD_BUTTON_LEFT_SHOULDER) &&
              kPadRightShoulder == static_cast<int>(SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER) &&
              kPadDpadUp == static_cast<int>(SDL_GAMEPAD_BUTTON_DPAD_UP) &&
              kPadDpadDown == static_cast<int>(SDL_GAMEPAD_BUTTON_DPAD_DOWN) &&
              kPadDpadLeft == static_cast<int>(SDL_GAMEPAD_BUTTON_DPAD_LEFT) &&
              kPadDpadRight == static_cast<int>(SDL_GAMEPAD_BUTTON_DPAD_RIGHT));
static_assert(kAxisLeftX == static_cast<int>(SDL_GAMEPAD_AXIS_LEFTX) &&
              kAxisLeftY == static_cast<int>(SDL_GAMEPAD_AXIS_LEFTY) &&
              kAxisRightX == static_cast<int>(SDL_GAMEPAD_AXIS_RIGHTX) &&
              kAxisRightY == static_cast<int>(SDL_GAMEPAD_AXIS_RIGHTY) &&
              kAxisLeftTrigger == static_cast<int>(SDL_GAMEPAD_AXIS_LEFT_TRIGGER) &&
              kAxisRightTrigger == static_cast<int>(SDL_GAMEPAD_AXIS_RIGHT_TRIGGER));

// Mapeo del conductor: el mando de cada acción en la tabla de platform/keys (sin menú de
// reasignación hasta los menús, fase 5), con la misma lista de controles que el copiloto
// (platform/pad_controls).
SDL_GamepadAxis to_axis(PadControl control) {
    const int index = pad_axis_index(control);
    return index < 0 ? SDL_GAMEPAD_AXIS_INVALID : static_cast<SDL_GamepadAxis>(index);
}

SDL_GamepadButton to_button(PadControl control) {
    const int index = pad_button_index(control);
    return index < 0 ? SDL_GAMEPAD_BUTTON_INVALID : static_cast<SDL_GamepadButton>(index);
}

struct PadBindings {
    SDL_GamepadAxis steer = to_axis(pad_for(action(DriveAction::SteerLeft)));
    SDL_GamepadAxis vertical = SDL_GAMEPAD_AXIS_LEFTY; // solo para no tomarlo por dirección
    SDL_GamepadAxis look_x = to_axis(pad_for(action(CameraAction::Look)));
    SDL_GamepadAxis look_y = SDL_GAMEPAD_AXIS_RIGHTY; // el otro eje del mismo stick
    SDL_GamepadAxis accelerate = to_axis(pad_for(action(DriveAction::Throttle)));
    SDL_GamepadAxis brake = to_axis(pad_for(action(DriveAction::Brake)));
    SDL_GamepadButton handbrake = to_button(pad_for(action(DriveAction::Handbrake)));
    SDL_GamepadButton reset = to_button(pad_for(action(DriveAction::Reset)));
    SDL_GamepadButton shift_down = to_button(pad_for(action(DriveAction::ShiftDown)));
    SDL_GamepadButton shift_up = to_button(pad_for(action(DriveAction::ShiftUp)));
};
const PadBindings kDriverPad{};

// SDL da false o 0 con un botón o un eje no válido; lo leído queda en reposo.
bool button(SDL_Gamepad* pad, SDL_GamepadButton b) {
    return b != SDL_GAMEPAD_BUTTON_INVALID && SDL_GetGamepadButton(pad, b);
}

// SDL da los sticks en [-32768, 32767] y los gatillos en [0, 32767].
float axis_value(SDL_Gamepad* pad, SDL_GamepadAxis axis) {
    if (axis == static_cast<int>(SDL_GAMEPAD_AXIS_INVALID)) {
        return 0.0f;
    }
    return std::max(-1.0f, static_cast<float>(SDL_GetGamepadAxis(pad, axis)) / 32767.0f);
}

SDL_Gamepad* open_pad(std::uint32_t id) {
    return id != 0 ? SDL_GetGamepadFromID(static_cast<SDL_JoystickID>(id)) : nullptr;
}

} // namespace

void Gamepads::set_shared(bool two_roles) {
    shared_ = two_roles;
    // Con dos papeles, SDL tiene que dar los mandos aunque ninguna ventana tenga el foco (por
    // defecto los ignora sin él). El aviso vale en marcha: SDL lo lee con un callback.
    const int want = two_roles ? 1 : 0;
    if (hint_ != want) {
        hint_ = want;
        SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, two_roles ? "1" : "0");
    }
}

PadState Gamepads::read(int steer_sensitivity_pct) {
    // Los candidatos son todos los mandos que lista SDL (no solo los que raylib ha abierto, que son
    // como mucho 4 y dependen de cuándo arrancó cada proceso): así las posiciones coinciden en las
    // dos ventanas. Solo se lee el elegido (o los abiertos, con un solo papel).
    PadCandidate candidates[kMaxListed];
    int listed_count = 0;
    int listed = 0;
    SDL_JoystickID* ids = SDL_GetGamepads(&listed);
    for (int i = 0; ids != nullptr && i < listed && listed_count < kMaxListed; ++i) {
        const char* path = SDL_GetGamepadPathForID(ids[i]);
        candidates[listed_count].id = ids[i];
        candidates[listed_count].path = path != nullptr ? path : "";
        ++listed_count;
    }
    const PadPick pick = pick_pad(candidates, listed_count, role_, shared_, manual_);

    PadReading readings[PadTracker::kMaxPads];
    int count = 0;
    std::uint32_t assigned = 0;
    for (int i = 0; i < listed_count && count < PadTracker::kMaxPads; ++i) {
        if (pick.mode == PadPick::Mode::None ||
            (pick.mode == PadPick::Mode::One && pick.index != i)) {
            continue;
        }
        // Solo los que raylib ha abierto: los demás no dan estado.
        SDL_Gamepad* pad = SDL_GetGamepadFromID(candidates[i].id);
        if (pad == nullptr) {
            continue;
        }
        PadReading& reading = readings[count++];
        reading.id = candidates[i].id;
        if (pick.mode == PadPick::Mode::One) {
            assigned = reading.id;
        }
        reading.left_x = axis_value(pad, kDriverPad.steer);
        reading.left_y = axis_value(pad, kDriverPad.vertical);
        reading.right_x = axis_value(pad, kDriverPad.look_x);
        // SDL da el stick hacia abajo como positivo; la mirada lo quiere hacia arriba.
        reading.right_y = -axis_value(pad, kDriverPad.look_y);
        reading.left_trigger = axis_value(pad, kDriverPad.brake);
        reading.right_trigger = axis_value(pad, kDriverPad.accelerate);
        reading.handbrake = button(pad, kDriverPad.handbrake);
        reading.reset = button(pad, kDriverPad.reset);
        reading.shift_down = button(pad, kDriverPad.shift_down);
        reading.shift_up = button(pad, kDriverPad.shift_up);
        // El mando crudo: todos los botones y los seis ejes; el copiloto lo reparte por su tabla.
        for (int b = 0; b < kPadButtonCount; ++b) {
            if (SDL_GetGamepadButton(pad, static_cast<SDL_GamepadButton>(b))) {
                reading.buttons |= std::uint32_t{1} << b;
            }
        }
        for (int a = 0; a < kPadAxisCount; ++a) {
            reading.axes[static_cast<std::size_t>(a)] =
                axis_value(pad, static_cast<SDL_GamepadAxis>(a));
        }
    }
    SDL_free(ids);
    // `connected` cuenta los mandos abiertos que ve el proceso, sean o no los suyos.
    int open = 0;
    for (int i = 0; i < listed_count; ++i) {
        open += SDL_GetGamepadFromID(candidates[i].id) != nullptr ? 1 : 0;
    }
    connected_ = open;
    if (assignment_news(assigned_id_, pick, assigned)) {
        news_ = true;
    }
    assigned_id_ = assigned;
    position_ = assigned != 0 ? pick.position : 0;
    return tracker_.update(readings, count, steer_sensitivity_pct);
}

std::uint32_t Gamepads::shown_id() const {
    return assigned_id_ != 0 ? assigned_id_ : tracker_.active_id();
}

bool Gamepads::take_assignment_news(std::string& text) {
    if (!news_) {
        return false;
    }
    news_ = false;
    if (assigned_id_ == 0) {
        text = "sin mando asignado";
        return true;
    }
    const char* name = active_name();
    const char* type = active_type();
    text = "mando " + std::to_string(position_) + ": " + (name != nullptr ? name : "sin nombre") +
           " (" + (type != nullptr ? type : "desconocido") + ")";
    return true;
}

void Gamepads::rumble(const Rumble& rumble) {
    SDL_Gamepad* pad = open_pad(shown_id());
    if (pad == nullptr || rumble.duration_ms <= 0) {
        return;
    }
    const auto motor = [](float value) {
        return static_cast<Uint16>(std::clamp(value, 0.0f, 1.0f) * 65535.0f);
    };
    SDL_RumbleGamepad(pad, motor(rumble.low), motor(rumble.high),
                      static_cast<Uint32>(rumble.duration_ms));
}

const char* Gamepads::active_name() const {
    SDL_Gamepad* pad = open_pad(shown_id());
    if (pad == nullptr) {
        return nullptr;
    }
    const char* name = SDL_GetGamepadName(pad);
    return name != nullptr ? name : "sin nombre";
}

const char* Gamepads::active_type() const {
    SDL_Gamepad* pad = open_pad(shown_id());
    if (pad == nullptr) {
        return nullptr;
    }
    const char* type = SDL_GetGamepadStringForType(SDL_GetGamepadType(pad));
    return type != nullptr ? type : "desconocido";
}

} // namespace rally::platform
