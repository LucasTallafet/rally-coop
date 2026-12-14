// controles (lote 8): el mando repartido por la tabla, los choques del mando, el guardián de los
// ajustes que reconstruyen el mundo, la ayuda en «<>», F10 y el cursor por defecto. Sin ventana ni
// mando.
#include "platform/copilot_dial_input.h"
#include "platform/copilot_keys.h"
#include "platform/demo_camera_keys.h"
#include "platform/demo_driver_feel_keys.h"
#include "platform/demo_measure_keys.h"
#include "platform/demo_screen_keys.h"
#include "platform/demo_world_keys.h"
#include "platform/demo_zone_modes_keys.h"
#include "platform/drive_keys.h"
#include "platform/input_shaping.h"
#include "platform/key_tables.h"
#include "platform/keys.h"
#include "platform/pad_controls.h"
#include "platform/tablet_cursor.h"

#include <doctest/doctest.h>

#include <string>
#include <vector>

using namespace rally::platform;

namespace {

KeyBinding pad_row(PadControl pad, std::uint8_t contexts) {
    KeyBinding b;
    b.pad = pad;
    b.contexts = contexts;
    return b;
}

std::uint32_t bit(int id) { return std::uint32_t{1} << id; }

// Una copia de la tabla con el `pad` de una fila cambiado.
std::vector<KeyBinding> with_pad(const KeyTable& table, std::uint8_t action, PadControl pad) {
    std::vector<KeyBinding> rows(key_table().begin(), key_table().end());
    for (KeyBinding& b : rows) {
        if (b.table == &table && b.action == action) {
            b.pad = pad;
        }
    }
    return rows;
}

} // namespace

TEST_CASE("controls: the new table has no clash, keys or pad") {
    CHECK(count_key_conflicts(key_table()) == 0);
}

TEST_CASE("controls: two rows of one window with the same pad control clash") {
    std::vector<KeyBinding> table(key_table().begin(), key_table().end());
    table.push_back(pad_row(PadControl::FaceEast, kContextCopilot));
    // La orientación del mapa ya lleva FaceEast en el copiloto: una más da un choque.
    CHECK(count_key_conflicts(table) == 1);
}

TEST_CASE("controls: the clash is by physical input, not by control value") {
    std::vector<KeyBinding> table;
    table.push_back(pad_row(PadControl::Shoulders, kContextCopilot));
    table.push_back(pad_row(PadControl::LeftShoulder, kContextCopilot));
    CHECK(count_key_conflicts(table) == 1);
    // Contextos disjuntos: ninguno.
    table[1].contexts = kContextZone;
    CHECK(count_key_conflicts(table) == 0);
    // Los ejes del stick derecho (mirar) y pulsarlo (R3) son entradas distintas.
    table = {pad_row(PadControl::RightStick, kContextCopilot),
             pad_row(PadControl::RightStickPress, kContextCopilot)};
    CHECK(count_key_conflicts(table) == 0);
    // Una pareja dentro de una misma fila no cuenta: la cruceta es una sola fila.
    table = {pad_row(PadControl::DPadVertical, kContextCopilot)};
    CHECK(count_key_conflicts(table) == 0);
    table.push_back(pad_row(PadControl::DPadVertical, kContextCopilot));
    CHECK(count_key_conflicts(table) == 1);
}

TEST_CASE("controls: every pad control of the table is a control gamepad.cpp reads") {
    // gamepad.cpp lee los kPadButtonCount botones y los kPadAxisCount ejes de pad_controls.h: un
    // control está leído si todas sus entradas caben ahí.
    const std::uint64_t read = ((std::uint64_t{1} << kPadButtonCount) - 1) |
                               (((std::uint64_t{1} << kPadAxisCount) - 1) << 32);
    int checked = 0;
    for (const KeyBinding& b : key_table()) {
        if (b.pad == PadControl::None) {
            continue;
        }
        INFO("fila ", b.text);
        CHECK(pad_inputs(b.pad) != 0);
        CHECK((pad_inputs(b.pad) & ~read) == 0);
        ++checked;
    }
    CHECK(checked > 10);
    // Los cuatro controles nuevos también.
    for (const PadControl c : {PadControl::Start, PadControl::FaceEast, PadControl::LeftStickPress,
                               PadControl::RightStickPress}) {
        CHECK(pad_inputs(c) != 0);
        CHECK(pad_button_index(c) >= 0);
        CHECK_FALSE(pad_text_doc(c).empty());
        CHECK_FALSE(pad_text_short(c).empty());
    }
}

TEST_CASE("controls: the stick and the counter pad of the copilot are free of its rows") {
    const std::uint64_t pick =
        (std::uint64_t{1} << (32 + kCopilotPickX)) | (std::uint64_t{1} << (32 + kCopilotPickY));
    const std::uint64_t step = pad_inputs(kCopilotStepControl);
    for (const KeyBinding& b : key_table()) {
        if ((b.contexts & kContextCopilot) == 0) {
            continue;
        }
        INFO("fila ", b.text);
        CHECK((pad_inputs(b.pad) & pick) == 0);
        CHECK((pad_inputs(b.pad) & step) == 0);
    }
}

TEST_CASE("controls: the dial triggers do not move with the driver's assignments") {
    // Una lectura cruda: gatillos, stick izquierdo y botones.
    PadState raw;
    raw.active = true;
    raw.axes[kAxisRightTrigger] = 0.9f;
    raw.axes[kAxisLeftTrigger] = 0.7f;
    raw.axes[kAxisLeftX] = 0.4f;
    raw.axes[kAxisLeftY] = -0.8f;
    raw.buttons = bit(kPadLeftShoulder) | bit(kPadWest) | bit(kPadSouth);
    const PadState base = copilot_pad(raw);
    CHECK(base.dial_secondary > 0.8f);
    CHECK(base.dial_distance > 0.6f);
    CHECK(base.pick_x == doctest::Approx(0.4f));
    CHECK(base.pick_y == doctest::Approx(0.8f));
    CHECK(base.shoulder_left);
    CHECK_FALSE(base.shoulder_right);
    CHECK(base.face_west);
    CHECK(base.dial_hazard); // Sur: los peligros

    // El acelerador, el freno y el eje de girar del conductor, cambiados de control.
    std::vector<KeyBinding> moved(key_table().begin(), key_table().end());
    for (KeyBinding& b : moved) {
        if (b.table == &kDriveKeys &&
            b.action == static_cast<std::uint8_t>(DriveAction::Throttle)) {
            b.pad = PadControl::LeftTrigger;
        } else if (b.table == &kDriveKeys &&
                   b.action == static_cast<std::uint8_t>(DriveAction::Brake)) {
            b.pad = PadControl::RightTrigger;
        } else if (b.table == &kDriveKeys &&
                   b.action == static_cast<std::uint8_t>(DriveAction::SteerLeft)) {
            b.pad = PadControl::RightStick;
        }
    }
    const PadState after = copilot_pad(raw, moved);
    CHECK(after.dial_secondary == base.dial_secondary);
    CHECK(after.dial_distance == base.dial_distance);
    CHECK(after.pick_x == base.pick_x);
    CHECK(after.pick_y == base.pick_y);
    CHECK(after.shoulder_left == base.shoulder_left);
    CHECK(after.dial_hazard == base.dial_hazard);
    // El freno de mano del conductor (Sur) movido a otro botón: el dial de peligros no cambia.
    std::vector<KeyBinding> handbrake_moved(key_table().begin(), key_table().end());
    for (KeyBinding& b : handbrake_moved) {
        if (b.table == &kDriveKeys &&
            b.action == static_cast<std::uint8_t>(DriveAction::Handbrake)) {
            b.pad = PadControl::FaceEast;
        }
    }
    CHECK(copilot_pad(raw, handbrake_moved).dial_hazard);
    // Y sí lee de la tabla del copiloto: sin Sur pulsado, no se abre.
    PadState no_south = raw;
    no_south.buttons &= ~bit(kPadSouth);
    CHECK_FALSE(copilot_pad(no_south).dial_hazard);

    // Y sí lee de la tabla del copiloto: cambiando el gatillo del secundario, el valor cambia.
    const auto swapped =
        with_pad(kCopilotKeys, static_cast<std::uint8_t>(CopilotAction::DialSecondary),
                 PadControl::LeftTrigger);
    const PadState other = copilot_pad(raw, swapped);
    CHECK(other.dial_secondary < base.dial_secondary);
    CHECK(other.dial_secondary == doctest::Approx(base.dial_distance));
}

TEST_CASE("controls: the copilot cursor pad and the counter pad come from the raw pad") {
    PadState raw;
    raw.buttons = bit(kPadDpadUp) | bit(kPadDpadRight);
    const PadState v = copilot_pad(raw);
    CHECK(v.dpad_up);
    CHECK_FALSE(v.dpad_down);
    CHECK(v.dpad_right);
    CHECK_FALSE(v.dpad_left);
}

TEST_CASE("controls: pressed buttons are the edges of each pad, a new pad gives none") {
    PadTracker tracker;
    PadReading a;
    a.id = 1;
    a.buttons = bit(kPadSouth);
    PadState s = tracker.update(&a, 1);
    CHECK(s.active);
    CHECK(s.pressed == 0); // primera lectura: nada
    a.buttons = bit(kPadSouth) | bit(kPadStart);
    s = tracker.update(&a, 1);
    CHECK(s.pressed == bit(kPadStart));
    s = tracker.update(&a, 1);
    CHECK(s.pressed == 0); // mantenido: sin flanco
    // Un segundo mando que ya mantiene Start no da un flanco al pasar a activo.
    PadReading two[2] = {a, a};
    two[1].id = 2;
    two[0].buttons = 0;
    s = tracker.update(two, 2);
    two[0].buttons = 0;
    s = tracker.update(two, 2);
    CHECK(tracker.active_id() == 2);
    CHECK(s.pressed == 0);
}

TEST_CASE("controls: pad_pressed needs the action, its context and a new press") {
    const std::uint32_t start = bit(kPadStart);
    const std::uint32_t back = bit(kPadBack);
    CHECK(pad_pressed(action(MeasureAction::Pause), kContextZone, start));
    CHECK_FALSE(pad_pressed(action(MeasureAction::Pause), kContextZone, back));
    CHECK_FALSE(pad_pressed(action(MeasureAction::Pause), kContextCopilot, start));
    CHECK(pad_pressed(action(CameraAction::Camera), kContextStage, back));
    CHECK_FALSE(pad_pressed(action(CameraAction::Camera), kContextCopilot, back));
    CHECK(pad_pressed(action(CopilotAction::Camera), kContextCopilot, bit(kPadRightStick)));
    CHECK(pad_pressed(action(CopilotAction::MapOrientation), kContextCopilot, bit(kPadEast)));
    CHECK(pad_pressed(action(CopilotAction::CursorDefault), kContextCopilot, bit(kPadLeftStick)));
    CHECK_FALSE(pad_pressed(action(CopilotAction::CursorDefault), kContextCopilot, 0));
}

TEST_CASE("controls: the key gate lets a stopped car or a pause change the world") {
    const double ten_kmh = 10.0 / 3.6;
    CHECK_FALSE(make_key_gate(ten_kmh, false).allowed);
    CHECK(make_key_gate(0.0, false).allowed);
    CHECK(make_key_gate(0.55, false).allowed);
    CHECK_FALSE(make_key_gate(kKeyStopSpeed, false).allowed); // «<» estricto
    CHECK(make_key_gate(ten_kmh, true).allowed);
    KeyBinding marked;
    marked.needs_stop = true;
    KeyBinding free_row;
    CHECK_FALSE(key_gate_allows(marked, make_key_gate(ten_kmh, false)));
    CHECK(key_gate_allows(marked, make_key_gate(0.0, false)));
    CHECK(key_gate_allows(free_row, make_key_gate(ten_kmh, false)));
}

TEST_CASE("controls: exactly the 16 rebuilding actions need the car stopped") {
    const ActionRef marked[] = {action(WorldAction::Abs),
                                action(WorldAction::TractionControl),
                                action(WorldAction::Suspension),
                                action(WorldAction::Gearbox),
                                action(WorldAction::ReloadCar),
                                action(WorldAction::SteerAssist),
                                action(WorldAction::NextCar),
                                action(WorldAction::ResetWorld),
                                action(ZoneModeAction::NextSurface),
                                action(ZoneModeAction::NextTrial),
                                action(ZoneModeAction::RoadSurface),
                                action(ZoneModeAction::StageIrregularity),
                                action(ZoneModeAction::ZoneStart),
                                action(ZoneModeAction::ToggleArena),
                                action(ZoneModeAction::BlindMode),
                                action(ZoneModeAction::FarOrigin)};
    for (const ActionRef& a : marked) {
        CHECK(action_needs_stop(a));
    }
    int rows = 0;
    for (const KeyBinding& b : key_table()) {
        rows += b.needs_stop ? 1 : 0;
    }
    CHECK(rows == 17); // ninguna más (con 8 / 9, los perfiles): 4/5, F7, F9, F4, H y la depuración
                       // se quedan libres
    CHECK_FALSE(action_needs_stop(action(WorldAction::SensitivityDown)));
    CHECK_FALSE(action_needs_stop(action(WorldAction::SteerDevice)));
    CHECK_FALSE(action_needs_stop(action(CameraAction::HeadMotion)));
    CHECK_FALSE(action_needs_stop(action(DriverFeelAction::Volume)));
    CHECK_FALSE(action_needs_stop(action(ScreenAction::Help)));
    CHECK_FALSE(action_needs_stop(action(MeasureAction::FrameRate)));
    CHECK_FALSE(action_needs_stop(action(MeasureAction::Pause)));
    // El documento lo dice solo en esas filas.
    const std::string doc = keys_markdown(key_table());
    std::size_t count = 0;
    for (std::size_t at = doc.find("solo con el coche parado"); at != std::string::npos;
         at = doc.find("solo con el coche parado", at + 1)) {
        ++count;
    }
    CHECK(count == 17);
}

TEST_CASE("controls: F10 is the monitor and 30 fps key and F is free in the game") {
    CHECK(static_cast<int>(Key::F10) == 299);
    CHECK(chords_for(action(MeasureAction::FrameRate))[0].key == Key::F10);
    CHECK(key_label(Key::F10) == "F10");
}

TEST_CASE("controls: the help opens with H and with <> and not with a dial open") {
    const auto chords = chords_for(action(ScreenAction::Help));
    bool h = false;
    bool iso = false;
    for (const KeyChord& c : chords) {
        h = h || c.key == Key::H;
        iso = iso || c.key == Key::IsoLess;
    }
    CHECK(h);
    CHECK(iso);
    CHECK(key_label(Key::IsoLess) == "<>");
    CHECK(count_key_conflicts(key_table()) == 0);
    CHECK(next_help_page(-1, 3, true, false) == 0);
    CHECK(next_help_page(-1, 3, true, true) == -1);
    CHECK(next_help_page(2, 3, true, false) == -1);
    CHECK(next_help_page(0, 3, true, true) == 0);
}

TEST_CASE("controls: the cursor default is asked by Home or L3 and not with a dial open") {
    CHECK(cursor_default_requested(true, false, false));
    CHECK(cursor_default_requested(false, true, false));
    CHECK_FALSE(cursor_default_requested(false, false, false));
    CHECK_FALSE(cursor_default_requested(true, true, true));
}

TEST_CASE("controls: use_default drops the hand-placed cursor and keeps what was sung") {
    const std::vector<rally::game::DirectionChange> changes = {
        {100.0, 150.0, 0.5}, {300.0, 350.0, -0.5}, {500.0, 550.0, 0.5}};
    constexpr double kDt = 1.0 / 60.0;
    TabletCursor c;
    c.update(changes, 0.0, 1000.0, 0, kDt);
    CHECK(c.s() == doctest::Approx(100.0));
    c.update(changes, 0.0, 1000.0, 1, kDt); // salta a mano
    c.update(changes, 0.0, 1000.0, 0, kDt);
    CHECK(c.manual());
    CHECK(c.s() == doctest::Approx(300.0));
    c.use_default();
    c.update(changes, 0.0, 1000.0, 0, kDt);
    CHECK_FALSE(c.manual());
    CHECK(c.s() == doctest::Approx(100.0));

    // Con una nota enviada pendiente del estado del host, no vuelve al cambio recién cantado.
    TabletCursor sung;
    sung.update(changes, 0.0, 1000.0, 0, kDt);
    sung.note_sent(100.0, 1);
    sung.update(changes, 0.0, 1000.0, 0, kDt);
    CHECK(sung.s() == doctest::Approx(300.0));
    sung.update(changes, 0.0, 1000.0, 1, kDt);
    sung.update(changes, 0.0, 1000.0, 0, kDt);
    CHECK(sung.s() == doctest::Approx(500.0));
    sung.use_default();
    sung.update(changes, 0.0, 1000.0, 0, kDt);
    CHECK_FALSE(sung.manual());
    CHECK(sung.s() == doctest::Approx(300.0));
}
