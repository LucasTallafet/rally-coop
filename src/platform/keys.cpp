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

namespace {

// Cómo se llama y se explica cada control del mando. `names`: el nombre del botón en Xbox,
// PlayStation y Switch Pro (en la ayuda; en el documento, los tres); vacío en los controles que se
// llaman igual en las tres familias, que enseñan `same`. Etiquetas en Latin-1 (la fuente de
// raylib).
struct PadNames {
    PadControl control;
    const char* doc; // qué es, en el documento
    const char*
        same; // si no cambia de nombre: lo que se enseña en el documento (en la ayuda, corto)
    std::array<const char*, kPadFamilyCount> names;
    // Los nombres del documento si añaden algo a los de la ayuda (el modelo); si no, nullptr.
    std::array<const char*, kPadFamilyCount> doc_names{};
};

constexpr std::array<PadNames, 17> kPadNames = {{
    {PadControl::LeftStickX, "", "stick izquierdo", {}},
    {PadControl::RightStick, "", "stick derecho", {}},
    {PadControl::RightTrigger, "gatillo derecho", "", {"RT", "R2", "ZR"}},
    {PadControl::LeftTrigger, "gatillo izquierdo", "", {"LT", "L2", "ZL"}},
    {PadControl::FaceSouth, "botón de abajo de la cara derecha", "", {"A", "Cruz", "B"}},
    {PadControl::FaceNorth, "botón de arriba de la cara derecha", "", {"Y", "Triángulo", "X"}},
    {PadControl::LeftShoulder, "hombro izquierdo", "", {"LB", "L1", "L"}},
    {PadControl::RightShoulder, "hombro derecho", "", {"RB", "R1", "R"}},
    {PadControl::DPadVertical, "", "cruceta arriba / abajo", {}},
    {PadControl::Shoulders, "los dos hombros", "", {"LB/RB", "L1/R1", "L/R"}},
    {PadControl::DPadHorizontal, "", "cruceta izquierda / derecha", {}},
    {PadControl::FaceWest, "botón de la izquierda de la cara derecha", "", {"X", "Cuadrado", "Y"}},
    {PadControl::Back,
     "botón de atrás",
     "",
     {"View", "Share/Create", "-"},
     {"View (Back en el 360)", "Share/Create (Select en el PS3)", "-"}},
    {PadControl::FaceEast, "botón de la derecha de la cara derecha", "", {"B", "Círculo", "A"}},
    {PadControl::Start,
     "botón de inicio",
     "",
     {"Menu", "Options", "+"},
     {"Menu (Start en el 360)", "Options (Start en el PS3)", "+"}},
    {PadControl::LeftStickPress, "pulsar el stick izquierdo", "", {"LS", "L3", "LS"}},
    {PadControl::RightStickPress, "pulsar el stick derecho", "", {"RS", "R3", "RS"}},
}};

const PadNames* find_pad_names(PadControl pad) {
    for (const PadNames& n : kPadNames) {
        if (n.control == pad) {
            return &n;
        }
    }
    return nullptr;
}

} // namespace

PadFamily pad_family_from_type(const char* type) {
    if (type == nullptr) {
        return PadFamily::Xbox;
    }
    const std::string_view t(type);
    if (t.starts_with("ps")) {
        return PadFamily::PlayStation;
    }
    if (t.starts_with("switch") || t.starts_with("joycon")) {
        return PadFamily::Switch;
    }
    return PadFamily::Xbox;
}

std::string_view pad_family_name(PadFamily family) {
    switch (family) {
    case PadFamily::Xbox:
        return "Xbox";
    case PadFamily::PlayStation:
        return "PlayStation";
    case PadFamily::Switch:
        return "Switch Pro";
    }
    return "";
}

std::string pad_text_doc(PadControl pad) {
    const PadNames* n = find_pad_names(pad);
    if (n == nullptr) {
        return "";
    }
    if (n->names[0] == nullptr) {
        return n->same;
    }
    std::string text = n->doc;
    text += " (";
    for (int f = 0; f < kPadFamilyCount; ++f) {
        if (f > 0) {
            text += ", ";
        }
        const char* const doc_name = n->doc_names[static_cast<std::size_t>(f)];
        text += doc_name != nullptr ? doc_name : n->names[static_cast<std::size_t>(f)];
        text += ' ';
        text += pad_family_name(static_cast<PadFamily>(f));
    }
    text += ')';
    return text;
}

std::string_view pad_text_short(PadControl pad, PadFamily family, const char* type) {
    const PadNames* n = find_pad_names(pad);
    if (n == nullptr) {
        return "";
    }
    if (type != nullptr && (pad == PadControl::Back || pad == PadControl::Start)) {
        const std::string_view t(type);
        const bool back = pad == PadControl::Back;
        if (t == "xbox360") {
            return back ? "Back" : "Start";
        }
        if (t == "ps3") {
            return back ? "Select" : "Start";
        }
        if (t == "ps4") {
            return back ? "Share" : "Options";
        }
        if (t == "ps5") {
            return back ? "Create" : "Options";
        }
    }
    if (n->names[0] != nullptr) {
        return n->names[static_cast<std::size_t>(family)];
    }
    // Los que no cambian de nombre, en corto (la ayuda es estrecha).
    switch (pad) {
    case PadControl::LeftStickX:
        return "stick izq.";
    case PadControl::RightStick:
        return "stick der.";
    case PadControl::DPadVertical:
        return "cruceta";
    case PadControl::DPadHorizontal:
        return "cruceta izq./der.";
    default:
        break;
    }
    return n->same;
}

std::string binding_label_doc(const KeyBinding& binding) {
    std::string text = keys_text(binding);
    if (binding.pad != PadControl::None) {
        text += text.empty() ? "" : " · ";
        text += pad_text_doc(binding.pad);
    }
    return text;
}

std::string binding_label_short(const KeyBinding& binding, PadFamily family, const char* type) {
    std::string text = keys_text(binding, true);
    if (binding.pad != PadControl::None) {
        text += text.empty() ? "" : " · ";
        text += pad_text_short(binding.pad, family, type);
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
