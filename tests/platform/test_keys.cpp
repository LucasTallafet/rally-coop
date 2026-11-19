#include "platform/copilot_keys.h"
#include "platform/demo_camera_keys.h"
#include "platform/demo_screen_keys.h"
#include "platform/demo_world_keys.h"
#include "platform/demo_zone_modes_keys.h"
#include "platform/drive_keys.h"
#include "platform/key_tables.h"
#include "platform/keys.h"
#include "platform/ui_text.h"
#include "platform/window_keys.h"

#include <doctest/doctest.h>

#include <array>
#include <fstream>
#include <sstream>
#include <string>

using rally::platform::ActionRef;
using rally::platform::count_key_conflicts;
using rally::platform::Key;
using rally::platform::KeyBinding;
using rally::platform::KeyBlock;
using rally::platform::KeyChord;
using rally::platform::PadControl;

namespace {

KeyBinding row(std::uint8_t action, KeyChord a, KeyChord b, std::uint8_t contexts) {
    KeyBinding binding;
    binding.action = action;
    binding.keys = {a, b};
    binding.contexts = contexts;
    return binding;
}

constexpr KeyChord plain(Key key) { return KeyChord{key, false}; }
constexpr KeyChord with_alt(Key key) { return KeyChord{key, true}; }

std::string read_text(const char* path) {
    std::ifstream file(path, std::ios::binary);
    std::ostringstream text;
    text << file.rdbuf();
    std::string out;
    for (const char c : text.str()) {
        if (c != '\r') {
            out += c; // git puede dejarlo con CRLF
        }
    }
    return out;
}

std::string trim_newlines(std::string s) {
    while (!s.empty() && s.front() == '\n') {
        s.erase(s.begin());
    }
    while (!s.empty() && s.back() == '\n') {
        s.pop_back();
    }
    return s;
}

} // namespace

TEST_CASE("keys: no key is repeated within a context") {
    CHECK(count_key_conflicts(rally::platform::key_table()) == 0);
}

TEST_CASE("keys: G is shared only by contexts that are never active together") {
    // G: superficie en la zona y siguiente prueba a ciegas.
    using rally::platform::action;
    using rally::platform::ZoneModeAction;
    CHECK(rally::platform::chords_for(action(ZoneModeAction::NextSurface))[0].key == Key::G);
    CHECK(rally::platform::chords_for(action(ZoneModeAction::NextTrial))[0].key == Key::G);
    CHECK((rally::platform::contexts_for(action(ZoneModeAction::NextSurface)) &
           rally::platform::contexts_for(action(ZoneModeAction::NextTrial))) == 0);
}

TEST_CASE("keys: a repeated key in overlapping contexts is a conflict") {
    using namespace rally::platform;
    const std::array clash = {row(0, plain(Key::P), {}, kContextAll),
                              row(1, plain(Key::P), {}, kContextArena)};
    CHECK(count_key_conflicts(clash) == 1);
    const std::array apart = {row(0, plain(Key::G), {}, kContextZone),
                              row(1, plain(Key::G), {}, kContextBlind)};
    CHECK(count_key_conflicts(apart) == 0);
}

TEST_CASE("keys: Enter and Alt+Enter are different keys") {
    using namespace rally::platform;
    const std::array both = {row(0, plain(Key::F11), with_alt(Key::Enter), kContextAll),
                             row(1, plain(Key::Enter), {}, kContextAll)};
    CHECK(count_key_conflicts(both) == 0);
    const std::array twice = {row(0, plain(Key::F11), with_alt(Key::Enter), kContextAll),
                              row(1, with_alt(Key::Enter), {}, kContextZone)};
    CHECK(count_key_conflicts(twice) == 1);
}

TEST_CASE("keys: every action has exactly one row") {
    // En cada tabla, cada acción de su enum en una fila (como acción o como pareja) y con tecla.
    using namespace rally::platform;
    for (const KeyTable* t : key_tables()) {
        INFO("tabla ", t->name);
        std::array<int, 256> seen{};
        for (const KeyBinding& b : key_table()) {
            if (b.table != t) {
                continue;
            }
            REQUIRE(b.action != kNoAction);
            ++seen[b.action];
            if (b.pair_action != kNoAction) {
                ++seen[b.pair_action];
            }
        }
        for (int a = 0; a < 256; ++a) {
            INFO("acción ", a);
            CHECK(seen[static_cast<std::size_t>(a)] == (a < t->action_count ? 1 : 0));
            if (a < t->action_count) {
                // Con tecla o con mando (la fila de mirar es solo del stick derecho).
                const ActionRef ref{t, static_cast<std::uint8_t>(a)};
                CHECK((chords_for(ref)[0].key != Key::None || pad_for(ref) != PadControl::None));
            }
        }
    }
    // Todas las filas de todas las tablas están en la junta.
    std::size_t rows = 0;
    for (const KeyTable* t : key_tables()) {
        rows += t->rows.size();
    }
    CHECK(key_table().size() == rows);
}

TEST_CASE("keys: a key repeated in two component tables is a conflict") {
    // Las tablas de los componentes se escriben por separado: la junta es la que ve el choque.
    using namespace rally::platform;
    const std::array<KeyBinding, 1> a_rows = {row(0, plain(Key::P), {}, kContextAll)};
    const std::array<KeyBinding, 1> b_rows = {row(0, plain(Key::P), {}, kContextZone)};
    const std::array<KeyBinding, 1> c_rows = {row(0, plain(Key::K), {}, kContextAll)};
    const KeyTable a{"a", a_rows, 1};
    const KeyTable b{"b", b_rows, 1};
    const KeyTable c{"c", c_rows, 1};
    const std::array<const KeyTable*, 2> clash = {&a, &b};
    CHECK(count_key_conflicts(join_key_tables(clash)) == 1);
    const std::array<const KeyTable*, 2> apart = {&a, &c};
    CHECK(count_key_conflicts(join_key_tables(apart)) == 0);
}

TEST_CASE("keys: the seat has no gamepad control") {
    using rally::platform::action;
    using rally::platform::CameraAction;
    for (const CameraAction a :
         {CameraAction::SeatUp, CameraAction::SeatDown, CameraAction::SeatForward,
          CameraAction::SeatBack, CameraAction::SeatRight, CameraAction::SeatLeft}) {
        CHECK(rally::platform::pad_for(action(a)) == PadControl::None);
    }
}

TEST_CASE("keys: every label and text is drawable with the default font") {
    using namespace rally::platform;
    for (const KeyBinding& b : key_table()) {
        INFO(b.text);
        CHECK(in_default_font(binding_label_doc(b)));
        CHECK(in_default_font(binding_label_short(b)));
        CHECK(in_default_font(b.text));
        CHECK(in_default_font(b.detail));
    }
    for (int block = 0; block < kKeyBlockCount; ++block) {
        CHECK(in_default_font(key_block_name(static_cast<KeyBlock>(block))));
    }
}

TEST_CASE("keys: pair rows join their keys") {
    using namespace rally::platform;
    for (const KeyBinding& b : key_table()) {
        const ActionRef ref{b.table, b.action};
        const ActionRef steer = action(DriveAction::SteerLeft);
        const ActionRef fullscreen = action(WindowAction::Fullscreen);
        if (ref.table == steer.table && ref.index == steer.index) {
            CHECK(binding_label_doc(b) == "A/D o Izquierda/Derecha · stick izquierdo");
            CHECK(binding_label_short(b) == "A/D o Izq./Der. · stick izq.");
        }
        if (ref.table == fullscreen.table && ref.index == fullscreen.index) {
            CHECK(keys_text(b) == "F11 o Alt+Intro");
        }
    }
}

TEST_CASE("keys: sensitivity keys 4 and 5 are one pair row in the drive block") {
    using namespace rally::platform;
    int found = 0;
    for (const KeyBinding& b : key_table()) {
        if (b.table == action(WorldAction::SensitivityDown).table &&
            b.action == static_cast<std::uint8_t>(WorldAction::SensitivityDown)) {
            ++found;
            CHECK(b.pair_action == static_cast<std::uint8_t>(WorldAction::SensitivityUp));
            CHECK(b.keys[0].key == Key::Four);
            CHECK(b.pair_keys[0].key == Key::Five);
            CHECK(b.block == KeyBlock::Drive);
            CHECK(b.contexts == kContextAll);
            CHECK(keys_text(b) == "4/5");
        }
    }
    CHECK(found == 1);
    CHECK(chords_for(action(WorldAction::SensitivityUp))[0].key == Key::Five);
}

TEST_CASE("keys: docs/teclas.md matches the generated table") {
    const std::string doc = read_text(RALLY_SOURCE_DIR "/docs/teclas.md");
    REQUIRE_FALSE(doc.empty());
    const std::string begin_marker = "<!-- teclas:";
    const std::string end_marker = "<!-- fin de teclas -->";
    const std::size_t begin = doc.find(begin_marker);
    REQUIRE(begin != std::string::npos);
    const std::size_t content = doc.find('\n', begin);
    const std::size_t end = doc.find(end_marker, content);
    REQUIRE(end != std::string::npos);
    const std::string in_doc = trim_newlines(doc.substr(content, end - content));
    const std::string generated =
        trim_newlines(rally::platform::keys_markdown(rally::platform::key_table()));
    if (in_doc != generated) {
        // Para copiarla al documento.
        MESSAGE("tabla generada:\n", generated);
    }
    CHECK(in_doc == generated);
}

TEST_CASE("keys: every action is valid in its contexts and in no other") {
    using namespace rally::platform;
    constexpr std::uint8_t kSingles[] = {kContextZone, kContextBlind, kContextArena, kContextStage,
                                         kContextCopilot};
    int checked = 0;
    for (const KeyBinding& b : key_table()) {
        for (const std::uint8_t action_index : {b.action, b.pair_action}) {
            if (action_index == kNoAction) {
                continue;
            }
            const ActionRef ref{b.table, action_index};
            INFO("tabla ", b.table->name, " acción ", int{action_index});
            for (const std::uint8_t context : kSingles) {
                CHECK(action_valid_in(ref, context) == ((b.contexts & context) != 0));
            }
            // Cada bit de b.contexts es válido y los contextos que no tiene, no.
            CHECK(action_valid_in(ref, b.contexts));
            CHECK_FALSE(action_valid_in(ref, static_cast<std::uint8_t>(~b.contexts & 31)));
            CHECK_FALSE(action_valid_in(ref, 0));
            ++checked;
        }
    }
    CHECK(checked > 40);
    // Una acción que no está en la tabla no vale en ningún contexto.
    CHECK_FALSE(action_valid_in(ActionRef{}, kContextAll | kContextCopilot));
}

TEST_CASE("keys: the copilot's own keys fire in the copilot window and not in the game") {
    using namespace rally::platform;
    const ActionRef z = action(CopilotAction::SimulatedNet);
    for (const std::uint8_t game :
         {kContextZone, kContextBlind, kContextArena, kContextStage, kContextAll}) {
        CHECK_FALSE(action_valid_in(z, game));
    }
    CHECK(action_valid_in(z, kCopilotKeyContext));
    // Las del juego que la ventana del copiloto lee, en su contexto: F3, F1, H y F11; la cámara es
    // la propia del copiloto (Tab · R3; la del conductor, Tab · Back, ya no vale en su ventana).
    CHECK(action_valid_in(action(CopilotAction::Camera), kCopilotKeyContext));
    CHECK_FALSE(action_valid_in(action(CameraAction::Camera), kCopilotKeyContext));
    for (const ActionRef a : {action(ScreenAction::DebugPanel), action(ScreenAction::Perf),
                              action(ScreenAction::Help), action(WindowAction::Fullscreen)}) {
        CHECK(action_valid_in(a, kCopilotKeyContext));
        CHECK(action_valid_in(a, kContextZone));
    }
    // Mirar con la cabeza vale en las dos ventanas y en todos los contextos del juego.
    const ActionRef look = action(CameraAction::Look);
    for (const std::uint8_t c :
         {kContextZone, kContextBlind, kContextArena, kContextStage, kContextCopilot}) {
        CHECK(action_valid_in(look, c));
    }
    CHECK(pad_for(look) == PadControl::RightStick);
    CHECK(chords_for(look)[0].key == Key::None);
    // Las del recinto no valen en el copiloto.
    CHECK_FALSE(action_valid_in(action(ZoneModeAction::NextTrial), kCopilotKeyContext));
}

TEST_CASE("keys: in the stage mode G, M, U and Y do not work, and K works in all four contexts") {
    using namespace rally::platform;
    for (const ActionRef a :
         {action(ZoneModeAction::NextSurface), action(ZoneModeAction::BlindMode),
          action(ZoneModeAction::RoadSurface), action(ZoneModeAction::ZoneStart),
          action(ZoneModeAction::NextTrial), action(ZoneModeAction::FarOrigin)}) {
        CHECK_FALSE(action_valid_in(a, kContextStage));
    }
    // K recorre zona, tramo y recinto: vale en todos los contextos del juego, también a ciegas.
    const ActionRef toggle = action(ZoneModeAction::ToggleArena);
    for (const std::uint8_t c : {kContextZone, kContextBlind, kContextArena, kContextStage}) {
        CHECK(action_valid_in(toggle, c));
    }
    // Recolocar, el contador de rendimiento y las gráficas valen en el tramo.
    CHECK(action_valid_in(action(DriveAction::Reset), kContextStage));
    CHECK(action_valid_in(action(ScreenAction::Graphs), kContextStage));
    CHECK(action_valid_in(action(WorldAction::ResetWorld), kContextStage));
}
