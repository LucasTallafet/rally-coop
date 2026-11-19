#include "platform/pad_controls.h"

namespace rally::platform {

namespace {

constexpr std::uint64_t button(int id) { return std::uint64_t{1} << id; }
constexpr std::uint64_t axis(int id) { return std::uint64_t{1} << (32 + id); }
constexpr std::uint32_t mask32(int id) { return std::uint32_t{1} << id; }

} // namespace

std::uint64_t pad_inputs(PadControl control) {
    switch (control) {
    case PadControl::LeftStickX:
        return axis(kAxisLeftX);
    case PadControl::RightStick:
        return axis(kAxisRightX) | axis(kAxisRightY);
    case PadControl::RightTrigger:
        return axis(kAxisRightTrigger);
    case PadControl::LeftTrigger:
        return axis(kAxisLeftTrigger);
    case PadControl::FaceSouth:
        return button(kPadSouth);
    case PadControl::FaceNorth:
        return button(kPadNorth);
    case PadControl::FaceWest:
        return button(kPadWest);
    case PadControl::FaceEast:
        return button(kPadEast);
    case PadControl::LeftShoulder:
        return button(kPadLeftShoulder);
    case PadControl::RightShoulder:
        return button(kPadRightShoulder);
    case PadControl::Shoulders:
        return button(kPadLeftShoulder) | button(kPadRightShoulder);
    case PadControl::DPadVertical:
        return button(kPadDpadUp) | button(kPadDpadDown);
    case PadControl::DPadHorizontal:
        return button(kPadDpadLeft) | button(kPadDpadRight);
    case PadControl::Back:
        return button(kPadBack);
    case PadControl::Start:
        return button(kPadStart);
    case PadControl::LeftStickPress:
        return button(kPadLeftStick);
    case PadControl::RightStickPress:
        return button(kPadRightStick);
    case PadControl::None:
        break;
    }
    return 0;
}

std::uint32_t pad_buttons(PadControl control) {
    return static_cast<std::uint32_t>(pad_inputs(control) & 0xFFFFFFFFu);
}

PadPair pad_pair(PadControl control) {
    switch (control) {
    case PadControl::Shoulders:
        return {mask32(kPadLeftShoulder), mask32(kPadRightShoulder)};
    case PadControl::DPadVertical:
        return {mask32(kPadDpadUp), mask32(kPadDpadDown)};
    case PadControl::DPadHorizontal:
        return {mask32(kPadDpadLeft), mask32(kPadDpadRight)};
    default:
        break;
    }
    return {pad_buttons(control), 0};
}

int pad_axis_index(PadControl control) {
    switch (control) {
    case PadControl::LeftStickX:
        return kAxisLeftX;
    case PadControl::RightStick:
        return kAxisRightX;
    case PadControl::RightTrigger:
        return kAxisRightTrigger;
    case PadControl::LeftTrigger:
        return kAxisLeftTrigger;
    default:
        break;
    }
    return -1;
}

int pad_button_index(PadControl control) {
    const std::uint32_t mask = pad_buttons(control);
    if (mask == 0 || (mask & (mask - 1)) != 0) {
        return -1; // ninguno o varios
    }
    int index = 0;
    while (((mask >> index) & 1u) == 0) {
        ++index;
    }
    return index;
}

bool pad_pressed(ActionRef action, std::uint8_t context, std::uint32_t pressed,
                 std::span<const KeyBinding> table) {
    return action_valid_in(action, context, table) &&
           (pad_buttons(pad_for(action, table)) & pressed) != 0;
}

} // namespace rally::platform
