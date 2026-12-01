#include "platform/keys.h"

#include "platform/key_tables.h"
#include "platform/pad_controls.h"
#include "sim/sim_world.h"

#include <algorithm>
#include <cmath>

namespace rally::platform {

namespace {

const KeyBinding* find(ActionRef action, std::span<const KeyBinding> table, bool& pair) {
    for (const KeyBinding& b : table) {
        if (b.table != action.table) {
            continue;
        }
        if (b.action == action.index) {
            pair = false;
            return &b;
        }
        if (b.pair_action == action.index) {
            pair = true;
            return &b;
        }
    }
    return nullptr;
}

std::string chord_text(const KeyChord& chord, bool short_labels) {
    std::string text = chord.alt ? "Alt+" : "";
    text += short_labels ? key_label_short(chord.key) : key_label(chord.key);
    return text;
}

} // namespace

std::string_view key_label(Key key) {
    switch (key) {
#define RALLY_KEY_LABEL(name, raylib, value, label, short_label)                                   \
    case Key::name:                                                                                \
        return label;
        RALLY_KEYS(RALLY_KEY_LABEL)
#undef RALLY_KEY_LABEL
    case Key::IsoLess:
        return "<>";
    case Key::None:
        break;
    }
    return "";
}

std::string_view key_label_short(Key key) {
    switch (key) {
#define RALLY_KEY_SHORT(name, raylib, value, label, short_label)                                   \
    case Key::name:                                                                                \
        return short_label;
        RALLY_KEYS(RALLY_KEY_SHORT)
#undef RALLY_KEY_SHORT
    case Key::IsoLess:
        return "<>";
    case Key::None:
        break;
    }
    return "";
}

std::string_view key_block_name(KeyBlock block) {
    switch (block) {
    case KeyBlock::Drive:
        return "Conducir";
    case KeyBlock::CameraSeat:
        return "Cámara y asiento";
    case KeyBlock::Zone:
        return "Zona";
    case KeyBlock::Recording:
        return "Grabación";
    case KeyBlock::Debug:
        return "Depuración";
    case KeyBlock::General:
        return "General";
    case KeyBlock::Tablet:
        return "Tablet del copiloto";
    case KeyBlock::Count:
        break;
    }
    return "";
}

std::vector<KeyBinding> join_key_tables(std::span<const KeyTable* const> tables) {
    std::vector<KeyBinding> joined;
    for (const KeyTable* t : tables) {
        for (KeyBinding b : t->rows) {
            b.table = t;
            joined.push_back(b);
        }
    }
    std::stable_sort(joined.begin(), joined.end(), [](const KeyBinding& a, const KeyBinding& b) {
        return a.block != b.block ? a.block < b.block : a.order < b.order;
    });
    return joined;
}

std::span<const KeyBinding> key_table() {
    static const std::vector<KeyBinding> joined = join_key_tables(key_tables());
    return joined;
}

std::array<KeyChord, 2> chords_for(ActionRef action, std::span<const KeyBinding> table) {
    bool pair = false;
    const KeyBinding* b = find(action, table, pair);
    if (b == nullptr) {
        return {};
    }
    return pair ? b->pair_keys : b->keys;
}

PadControl pad_for(ActionRef action, std::span<const KeyBinding> table) {
    bool pair = false;
    const KeyBinding* b = find(action, table, pair);
    return b != nullptr ? b->pad : PadControl::None;
}

std::uint8_t contexts_for(ActionRef action, std::span<const KeyBinding> table) {
    bool pair = false;
    const KeyBinding* b = find(action, table, pair);
    return b != nullptr ? b->contexts : std::uint8_t{0};
}

bool action_valid_in(ActionRef action, std::uint8_t context, std::span<const KeyBinding> table) {
    return (contexts_for(action, table) & context) != 0;
}

KeyGate make_key_gate(double speed_mps, bool paused) {
    return KeyGate{paused || speed_mps < kKeyStopSpeed};
}

KeyGate make_key_gate(const sim::SimWorld& world, bool paused) {
    const sim::BodyVelocity v = world.car_velocity();
    const double speed = std::sqrt(static_cast<double>(v.vx) * static_cast<double>(v.vx) +
                                   static_cast<double>(v.vy) * static_cast<double>(v.vy) +
                                   static_cast<double>(v.vz) * static_cast<double>(v.vz));
    return make_key_gate(speed, paused);
}

bool key_gate_allows(const KeyBinding& binding, const KeyGate& gate) {
    return !binding.needs_stop || gate.allowed;
}

bool action_needs_stop(ActionRef action, std::span<const KeyBinding> table) {
    bool pair = false;
    const KeyBinding* b = find(action, table, pair);
    return b != nullptr && b->needs_stop;
}

KeyPress key_press_outcome(ActionRef action, bool hit, const KeyGate& gate,
                           std::span<const KeyBinding> table) {
    if (!hit) {
        return KeyPress::Idle;
    }
    bool pair = false;
    const KeyBinding* b = find(action, table, pair);
    if (b != nullptr && !key_gate_allows(*b, gate)) {
        return KeyPress::Blocked;
    }
    return KeyPress::Fire;
}

int count_key_conflicts(std::span<const KeyBinding> table) {
    struct Use {
        KeyChord chord;
        std::uint8_t contexts;
    };
    // Todas las teclas de la tabla con sus contextos, y los pares repetidos.
    const auto for_each_use = [&table](auto&& visit) {
        for (const KeyBinding& b : table) {
            for (const auto* keys : {&b.keys, &b.pair_keys}) {
                for (const KeyChord& chord : *keys) {
                    if (chord.key != Key::None) {
                        visit(Use{chord, b.contexts});
                    }
                }
            }
        }
    };
    int conflicts = 0;
    int i = 0;
    for_each_use([&](const Use& a) {
        int j = 0;
        for_each_use([&](const Use& b) {
            if (j > i && a.chord.key == b.chord.key && a.chord.alt == b.chord.alt &&
                (a.contexts & b.contexts) != 0) {
                ++conflicts;
            }
            ++j;
        });
        ++i;
    });
    // El mando: cada pareja de filas (una vez) con contextos que se cruzan y entradas en común.
    for (std::size_t a = 0; a < table.size(); ++a) {
        for (std::size_t b = a + 1; b < table.size(); ++b) {
            if ((table[a].contexts & table[b].contexts) != 0 &&
                (pad_inputs(table[a].pad) & pad_inputs(table[b].pad)) != 0) {
                ++conflicts;
            }
        }
    }
    return conflicts;
}

std::string keys_text(const KeyBinding& binding, bool short_labels) {
    std::string text;
    for (std::size_t i = 0; i < binding.keys.size(); ++i) {
        if (binding.keys[i].key == Key::None) {
            continue;
        }
        if (!text.empty()) {
            text += " o ";
        }
        text += chord_text(binding.keys[i], short_labels);
        if (binding.pair_action != kNoAction && binding.pair_keys[i].key != Key::None) {
            text += '/';
            text += chord_text(binding.pair_keys[i], short_labels);
        }
    }
    return text;
}

std::string_view pad_text_doc(PadControl pad) {
    switch (pad) {
    case PadControl::LeftStickX:
        return "stick izquierdo";
    case PadControl::RightStick:
        return "stick derecho";
    case PadControl::RightTrigger:
        return "gatillo derecho";
    case PadControl::LeftTrigger:
        return "gatillo izquierdo";
    case PadControl::FaceSouth:
        return "botón de abajo de la cara derecha (A Xbox, Cruz PlayStation, B Nintendo)";
    case PadControl::FaceNorth:
        return "botón de arriba de la cara derecha (Y Xbox, Triángulo PlayStation, X Nintendo)";
    case PadControl::LeftShoulder:
        return "hombro izquierdo (LB, L1, L)";
    case PadControl::RightShoulder:
        return "hombro derecho (RB, R1, R)";
    case PadControl::DPadVertical:
        return "cruceta arriba / abajo";
    case PadControl::Shoulders:
        return "hombros izquierdo y derecho (LB / RB, L1 / R1, L / R)";
    case PadControl::DPadHorizontal:
        return "cruceta izquierda / derecha";
    case PadControl::FaceWest:
        return "botón de la izquierda de la cara derecha (X Xbox, Cuadrado PlayStation, Y "
               "Nintendo)";
    case PadControl::Back:
        return "Back (Xbox), Share (PlayStation), - (Nintendo)";
    case PadControl::FaceEast:
        return "botón de la derecha de la cara derecha (B Xbox, Círculo PlayStation, A Nintendo)";
    case PadControl::Start:
        return "Start (Xbox), Options (PlayStation), + (Nintendo)";
    case PadControl::LeftStickPress:
        return "pulsar el stick izquierdo (L3)";
    case PadControl::RightStickPress:
        return "pulsar el stick derecho (R3)";
    case PadControl::None:
        break;
    }
    return "";
}

std::string_view pad_text_short(PadControl pad) {
    switch (pad) {
    case PadControl::LeftStickX:
        return "stick izq.";
    case PadControl::RightStick:
        return "stick der.";
    case PadControl::RightTrigger:
        return "gatillo der.";
    case PadControl::LeftTrigger:
        return "gatillo izq.";
    case PadControl::FaceSouth:
        return "abajo (A/Cruz/B)";
    case PadControl::FaceNorth:
        return "arriba (Y/Triángulo/X)";
    case PadControl::LeftShoulder:
        return "hombro izq.";
    case PadControl::RightShoulder:
        return "hombro der.";
    case PadControl::DPadVertical:
        return "cruceta";
    case PadControl::Shoulders:
        return "hombros";
    case PadControl::DPadHorizontal:
        return "cruceta izq./der.";
    case PadControl::FaceWest:
        return "izquierda (X/Cuadrado/Y)";
    case PadControl::Back:
        return "Back";
    case PadControl::FaceEast:
        return "derecha (B/Círculo/A)";
    case PadControl::Start:
        return "Start";
    case PadControl::LeftStickPress:
        return "L3";
    case PadControl::RightStickPress:
        return "R3";
    case PadControl::None:
        break;
    }
    return "";
}

std::string binding_label_doc(const KeyBinding& binding) {
    std::string text = keys_text(binding);
    if (binding.pad != PadControl::None) {
        text += text.empty() ? "" : " · ";
        text += pad_text_doc(binding.pad);
    }
    return text;
}

std::string binding_label_short(const KeyBinding& binding) {
    std::string text = keys_text(binding, true);
    if (binding.pad != PadControl::None) {
        text += text.empty() ? "" : " · ";
        text += pad_text_short(binding.pad);
    }
    return text;
}

std::string keys_markdown(std::span<const KeyBinding> table) {
    std::string out;
    for (int block = 0; block < kKeyBlockCount; ++block) {
        bool header = false;
        for (const KeyBinding& b : table) {
            if (static_cast<int>(b.block) != block) {
                continue;
            }
            if (!header) {
                out += "\n**";
                out += key_block_name(b.block);
                out += "**\n\n| Tecla / mando | Acción |\n| --- | --- |\n";
                header = true;
            }
            out += "| ";
            out += binding_label_doc(b);
            out += " | ";
            out += b.text;
            if (b.detail[0] != '\0') {
                out += ": ";
                out += b.detail;
            }
            if (b.needs_stop) {
                out += b.detail[0] != '\0' ? "; " : ": ";
                out += "solo con el coche parado (menos de 2 km/h) o en pausa";
            }
            out += " |\n";
        }
    }
    return out;
}

} // namespace rally::platform
