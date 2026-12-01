#include "platform/keys_raylib.h"

#include "platform/iso_key.h"

#include <raylib.h>

namespace rally::platform {

namespace {

// Cada tecla de la tabla tiene el valor de su KeyboardKey en raylib (el mensaje es el nombre de la
// tecla que no coincide).
#define RALLY_KEY_CHECK(name, raylib, value, label, short_label)                                   \
    static_assert(static_cast<int>(Key::name) == KEY_##raylib, #name);
RALLY_KEYS(RALLY_KEY_CHECK)
#undef RALLY_KEY_CHECK

bool alt_down() { return IsKeyDown(KEY_LEFT_ALT) || IsKeyDown(KEY_RIGHT_ALT); }

KeyGate g_gate;
bool g_blocked = false;

// Las teclas de raylib salvo la ISO, que raylib no tiene y se lee con SDL.
bool key_pressed(Key key) {
    return key == Key::IsoLess ? iso_key_pressed() : IsKeyPressed(static_cast<int>(key));
}
bool key_pressed_repeat(Key key) {
    return key == Key::IsoLess ? iso_key_pressed() : IsKeyPressedRepeat(static_cast<int>(key));
}
bool key_down(Key key) {
    return key == Key::IsoLess ? iso_key_down() : IsKeyDown(static_cast<int>(key));
}

// Orden: la acción vale en el contexto, la tecla está pulsada y, por último, el guardián. Una
// pulsación bloqueada solo se apunta si las dos primeras se cumplen.
template <typename Test>
bool any_chord(ActionRef action, std::uint8_t context, Test test) {
    if (!action_valid_in(action, context)) {
        return false;
    }
    bool hit = false;
    for (const KeyChord& chord : chords_for(action)) {
        if (chord.key != Key::None && test(chord)) {
            hit = true;
        }
    }
    const KeyPress outcome = key_press_outcome(action, hit, g_gate);
    if (outcome == KeyPress::Blocked) {
        g_blocked = true;
    }
    return outcome == KeyPress::Fire;
}

} // namespace

void set_key_gate(const KeyGate& gate) { g_gate = gate; }

bool take_blocked_key() {
    const bool blocked = g_blocked;
    g_blocked = false;
    return blocked;
}

void begin_key_frame() { iso_key_begin_frame(); }

int raylib_key(Key key) { return static_cast<int>(key); }

bool action_pressed(ActionRef action, std::uint8_t context) {
    const bool alt = alt_down();
    return any_chord(action, context, [alt](const KeyChord& chord) {
        return chord.alt == alt && key_pressed(chord.key);
    });
}

bool action_pressed_repeat(ActionRef action, std::uint8_t context) {
    const bool alt = alt_down();
    return any_chord(action, context, [alt](const KeyChord& chord) {
        return chord.alt == alt && (key_pressed(chord.key) || key_pressed_repeat(chord.key));
    });
}

bool action_down(ActionRef action, std::uint8_t context) {
    return any_chord(action, context, [](const KeyChord& chord) { return key_down(chord.key); });
}

bool action_down_or_pressed(ActionRef action, std::uint8_t context) {
    return any_chord(action, context, [](const KeyChord& chord) {
        return key_down(chord.key) || key_pressed(chord.key);
    });
}

} // namespace rally::platform
