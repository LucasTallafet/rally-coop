#include "platform/copilot_app.h"

#include "game/direction_changes.h"
#include "io/recording.h"
#include "net/address.h"
#include "net/copilot.h"
#include "platform/action_driver.h"
#include "platform/camera_space.h"
#include "platform/cockpit_draw.h"
#include "platform/connect_hint.h"
#include "platform/copilot_dial_input.h"
#include "platform/copilot_dials.h"
#include "platform/copilot_dials_layout.h"
#include "platform/copilot_keys.h"
#include "platform/copilot_view.h"
#include "platform/copilot_world.h"
#include "platform/cursor_capture.h"
#include "platform/debug_panel.h"
#include "platform/demo_camera.h"
#include "platform/demo_camera_keys.h"
#include "platform/demo_common.h"
#include "platform/demo_part.h"
#include "platform/demo_screen_keys.h"
#include "platform/dials_draw.h"
#include "platform/fixed_step_clock.h"
#include "platform/frame_pacer.h"
#include "platform/gamepad.h"
#include "platform/input_shaping.h"
#include "platform/keys_raylib.h"
#include "platform/link_notice.h"
#include "platform/pad_controls.h"
#include "platform/pad_roles.h"
#include "platform/perf_counter.h"
#include "platform/player_settings.h"
#include "platform/pointer_mode.h"
#include "platform/scene_draw.h"
#include "platform/screen_layout.h"
#include "platform/stage_scene.h"
#include "platform/tablet_cursor.h"
#include "platform/tablet_draw.h"
#include "platform/tablet_geometry.h"
#include "platform/tablet_ring.h"
#include "platform/tablet_view.h"
#include "platform/ui_text.h"
#include "platform/wheel_spin.h"
#include "platform/window.h"
#include "platform/zone_draw.h"
#include "sim/car_data.h"
#include "sim/check.h"
#include "sim/sim_world.h"

#include <SDL3/SDL_video.h>
#include <raylib.h>
#include <rlgl.h>

#include <algorithm>
#include <array>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace rally::platform {

using namespace demo;

namespace {

constexpr std::uint64_t kLinkSeed = 1; // red simulada repetible
constexpr Color kSky{40, 44, 52, 255};

const char* buffer_mode_name(net::BufferMode mode) {
    switch (mode) {
    case net::BufferMode::Fixed:
        return "fijo";
    case net::BufferMode::Local:
        return "local";
    case net::BufferMode::Auto:
        return "auto";
    case net::BufferMode::Holding:
        return "se mantiene";
    }
    return "";
}

Pose to_pose(const sim::BodyPose& body) {
    Pose pose;
    pose.position = {body.x, body.y, body.z};
    pose.rotation = {body.qx, body.qy, body.qz, body.qw};
    return pose;
}

// Ventana en la esquina inferior derecha del área útil del monitor donde se abrió (sin la barra
// de tareas), para que el conductor la vea junto a la suya en un solo monitor.
void place_window(int width, int height) {
    SDL_Window* window = SDL_GL_GetCurrentWindow();
    if (window == nullptr) {
        return;
    }
    SDL_Rect usable{};
    if (!SDL_GetDisplayUsableBounds(SDL_GetDisplayForWindow(window), &usable)) {
        return;
    }
    // Acotada a la zona útil: con una ventana tan alta como el monitor, la barra de título no se
    // sale por arriba.
    SetWindowPosition(std::max(usable.x, usable.x + usable.w - width),
                      std::max(usable.y, usable.y + usable.h - height));
}

class CopilotApp {
public:
    explicit CopilotApp(const CopilotArgs& args) {
        ctx_.overlay.set_kind(ScreenKind::Copilot);
        ctx_.copilot_seat = true; // vista 0: el asiento derecho, la de arranque
        rlSetClipPlanes(DemoCamera::kNearPlane, DemoCamera::kFarPlane);
        start_ns_ = now_ns();
        // ajustes.txt: solo se lee (bufer_red_ms); la ventana del copiloto nunca lo escribe.
        load_settings();
        net_.set_fixed_buffer(network_buffer_override(settings_));
        std::string error;
        connected_ok_ = net_.connect(args.address, args.port, error);
        // Con el host en este PC (una dirección de bucle local, también «localhost») hay dos
        // papeles: el mando de cada ventana se lee sin el foco (lote 9). Con otra dirección (el
        // compañero en otra casa, o la IP de Tailscale de este mismo PC), un solo papel: todos los
        // mandos y con el foco. Se decide después de connect, con la dirección resuelta; si falla,
        // un solo papel.
        two_roles_ = two_roles_copilot(connected_ok_, connected_ok_ && net_.server_local());
        gamepads_.set_shared(two_roles_);
        if (!connected_ok_) {
            // No se puede abrir el socket o la dirección no vale: se dice en pantalla.
            net::Ipv4 ip;
            const bool is_name = !net::parse_ipv4(args.address, ip) && args.address != "localhost";
            ctx_.overlay.set_message(Overlay::Message::Network,
                                     connect_failed_message(args.address, is_name, error), kError,
                                     kSettingsMessageNs);
        }
        last_status_ = std::string(net_.status());
    }

    bool update_and_draw(PerfCounter& perf, const FramePacer& pacer, const FixedStepClock& clock) {
        // Un solo reloj por fotograma para el servicio, la muestra y las estadísticas.
        const double now_s = static_cast<double>(now_ns() - start_ns_) * 1e-9;
        handle_keys(perf, now_s);
        net_.service(now_s);
        if (const std::optional<net::WorldInfo> info = net_.take_world()) {
            build_world(*info);
        }
        const std::string status(net_.status());
        if (status != last_status_) {
            last_status_ = status;
            ctx_.overlay.set_message(Overlay::Message::Network, "red: " + status, kText,
                                     kShortMessageNs);
        }
        // Una orden de la tablet rechazada por el host: no se ve de otro modo.
        const TabletNotice notice = tablet_notice(tablet_seen_, net_.tablet());
        tablet_seen_ = net_.tablet();
        if (notice.news && notice.result != game::Reject::Ok) {
            ctx_.overlay.set_message(Overlay::Message::Action,
                                     "tablet: " + reject_text(notice.result, nullptr), kError,
                                     kShortMessageNs);
        }
        update_link_notices(now_s);
        update_car(now_s);
        draw(now_s, perf, pacer, clock);
        return true;
    }

private:
    // ajustes.txt junto al exe (lote 10): el copiloto lo lee al arrancar y nunca lo escribe.
    void load_settings() {
        const std::string path =
            std::string(GetApplicationDirectory()) + std::string(kSettingsFileName);
        std::error_code missing;
        if (!std::filesystem::exists(utf8_path(path), missing)) {
            return;
        }
        std::string text;
        std::string error;
        if (!io::read_file(path, text, error)) {
            ctx_.overlay.set_message(Overlay::Message::Settings, "ajustes.txt: " + error, kError,
                                     kSettingsMessageNs);
            return;
        }
        std::vector<SettingsWarning> warnings;
        settings_ = parse_settings(text, warnings);
        if (!warnings.empty()) {
            std::string message = "ajustes.txt:";
            for (const SettingsWarning& w : warnings) {
                message += " línea " + std::to_string(w.line) + ", " + w.message + ";";
            }
            message.pop_back();
            ctx_.overlay.set_message(Overlay::Message::Settings, std::move(message), kError,
                                     kSettingsMessageNs);
        }
    }

    // La pista de conexión (5 s sin haber conectado nunca) y el aviso de red
    // (platform/link_notice).
    void update_link_notices(double now_s) {
        ever_connected_ = ever_connected_ || net_.stats().connected;
        if (connected_ok_ && !hint_shown_) {
            const std::string hint =
                connect_hint({net_.server_local(), ever_connected_, now_s - connect_s_});
            if (!hint.empty()) {
                hint_shown_ = true;
                ctx_.overlay.set_message(Overlay::Message::Network, "red: " + hint, kError,
                                         kSettingsMessageNs);
            }
        }
        const net::BufferInfo& info = net_.buffer_info();
        notice_ = link_notice_.update(now_s, info.quality.valid, info.quality.arrival_sigma_s,
                                      info.quality.loss);
    }

    void handle_keys(PerfCounter& perf, double now_s) {
        begin_key_frame();  // la tecla ISO «<>» (platform/iso_key)
        update_look(now_s); // lee el mando: sus botones valen en lo que sigue
        // Tab o R3: asiento / persecución / toda la zona (o fija); en el tramo, también la fija.
        // Con el mando solo con la ventana con el foco (con las dos ventanas en un PC, Back y R3 no
        // actúan en la que no lo tiene).
        if (action_pressed(action(CopilotAction::Camera), kCopilotKeyContext) ||
            pad_pressed(action(CopilotAction::Camera), kCopilotKeyContext, pad_pressed_)) {
            ctx_.view = next_camera_view(ctx_.view, DemoCamera::camera_view_count(ctx_.mode));
        }
        update_tablet_keys();
        if (action_pressed(action(ScreenAction::DebugPanel), kCopilotKeyContext)) {
            debug_.press();
        }
        // Con un dial abierto (con cualquier entrada) H no hace nada: no lo cancela.
        help_page_ = next_help_page(help_page_, ctx_.overlay.layout().help.pages,
                                    action_pressed(action(ScreenAction::Help), kCopilotKeyContext),
                                    dials_.open());
        if (action_pressed(action(ScreenAction::Perf), kCopilotKeyContext)) {
            perf.set_visible(!perf.visible());
        }
        if (action_pressed(action(CopilotAction::SimulatedNet), kCopilotKeyContext)) {
            level_ = next_simulated_net(level_);
            net_.set_impairment(simulated_net_params(level_), kLinkSeed);
            ctx_.overlay.set_message(Overlay::Message::Settings,
                                     "Z: red simulada " + std::string(simulated_net_name(level_)),
                                     kText, kShortMessageNs);
        }
    }

    // Mirar con la cabeza (stick derecho del mando y ratón); el ratón captura el cursor con el foco
    // y lo suelta al perderlo (Alt+Tab). Solo se nota con la cámara del asiento. El teclado y el
    // ratón son de la ventana con el foco; el mando, también, salvo con dos papeles (pad_counts):
    // entonces el del copiloto actúa siempre.
    void update_look(double now_s) {
        const bool focused = IsWindowFocused();
        const bool pad_acts = pad_counts(two_roles_, focused);
        // El mando crudo, siempre (mantiene al día el mando activo), y su vista del copiloto por la
        // tabla de teclas.
        const PadState raw = gamepads_.read();
        if (std::string news; gamepads_.take_assignment_news(news)) {
            ctx_.overlay.set_message(Overlay::Message::Settings, news, kText, kShortMessageNs);
        }
        pad_pressed_ = pad_acts ? raw.pressed : 0;
        const PadState pad = copilot_pad(raw);
        pad_dpad_up_ = pad.dpad_up;
        pad_dpad_down_ = pad.dpad_down;
        // El puntero (Espacio mantenido): el ratón sale de la captura y la cabeza se congela; al
        // soltar, el ratón vuelve a mirar desde donde estaba.
        // Con la tablet guardada no hay mapa donde pulsar: Espacio no hace nada.
        pointer_ =
            pointer_frame(focused && !tablet_hidden(net_.tablet()) &&
                              action_down(action(CopilotAction::Pointer), kCopilotKeyContext),
                          mouse_use(false, true, focused) != MouseUse::None);
        // Los diales (lote 7); con uno abierto la cabeza se congela, como con el puntero.
        update_dials(now_s, focused, pad_acts, pad);
        ctx_.head_look.set_frozen(pointer_.frozen || dials_.open());
        HeadLookInput look;
        look.dt_s = std::max(0.0, now_s - last_look_s_);
        last_look_s_ = now_s;
        if (pad_acts) {
            look.stick_x = pad.look.x;
            look.stick_y = pad.look.y;
        }
        cursor_.update(pointer_.capture);
        float dx = 0.0f;
        float dy = 0.0f;
        if (cursor_.take_delta(dx, dy)) {
            look.mouse_dx_px = dx;
            look.mouse_dy_px = dy;
        }
        look.recenter = cursor_.captured() && IsMouseButtonPressed(MOUSE_BUTTON_MIDDLE);
        ctx_.head_look.update(look);
    }

    // Lee las tres entradas de los diales, aplica la lógica y manda las órdenes que salgan.
    void update_dials(double now_s, bool focused, bool pad_acts, const PadState& pad) {
        const double dt = std::max(0.0, now_s - last_dials_s_);
        last_dials_s_ = now_s;
        cursor_note_i_ = -1;
        if (help_page_ >= 0 || !stage_present_ || tablet_hidden(net_.tablet())) {
            // Con la ayuda abierta o la tablet guardada los diales no se ven ni se abren; sin tramo
            // no hay a qué cantar.
            dials_.cancel();
            KeyDialReading blocked;
            blocked.left =
                focused && action_down(action(CopilotAction::DialLeft), kCopilotKeyContext);
            blocked.right =
                focused && action_down(action(CopilotAction::DialRight), kCopilotKeyContext);
            key_filter_.block(blocked);
            return;
        }
        KeyDialReading keys;
        const auto down = [focused](CopilotAction a) {
            return focused && action_down(action(a), kCopilotKeyContext);
        };
        const auto pressed = [focused](CopilotAction a) {
            return focused && action_pressed(action(a), kCopilotKeyContext);
        };
        keys.left = down(CopilotAction::DialLeft);
        keys.right = down(CopilotAction::DialRight);
        keys.secondary = down(CopilotAction::DialSecondary);
        keys.hazard = down(CopilotAction::DialHazard);
        keys.distance = down(CopilotAction::DialDistance);
        for (int i = 0; i < 8; ++i) {
            keys.number_pressed[static_cast<std::size_t>(i)] =
                pressed(static_cast<CopilotAction>(static_cast<int>(CopilotAction::Pick1) + i));
        }
        keys.erase_down = down(CopilotAction::Erase);
        const DialKind open_before = dials_.view().open;
        keys =
            key_filter_.apply(keys, open_before != DialKind::None && open_before != DialKind::Main);
        MouseDialReading mouse;
        mouse.enabled = focused && pointer_.clicks;
        mouse.left_down = IsMouseButtonDown(MOUSE_BUTTON_LEFT);
        mouse.left_pressed = IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
        mouse.x = static_cast<double>(GetMouseX());
        mouse.y = static_cast<double>(GetMouseY());
        const ScreenLayout& layout = ctx_.overlay.layout();
        dials_geometry_ =
            dials_geometry(layout.rect(Layer::DialsLeft), layout.rect(Layer::DialsRight), layout.m);
        const DialsInput in = merge_dials(
            merge_dials(pad_dials_.map(pad_acts ? pad : PadState{}), dials_from_keys(keys)),
            mouse_dials_.map(mouse, dials_geometry_));
        const bool cursor_valid = tablet_cursor_.valid();
        // Un peligro va a la última nota si existe y el cursor no se ha movido a mano desde que se
        // envió (el salto automático al siguiente cambio no cuenta).
        const bool attach = net_.notes().has_last && !tablet_cursor_.manual();
        // La nota del cursor (si la hay): con su ancla exacta, tal como llegó del host.
        const net::NotesState& notes = net_.notes();
        const int note_i =
            cursor_valid ? cursor_note_index(changes_, tablet_cursor_.s(), extra_.s, notes) : -1;
        CursorNote cursor_note;
        cursor_note_i_ = note_i;
        if (note_i >= 0) {
            cursor_note = {true, notes.anchors[static_cast<std::size_t>(note_i)]};
        }
        const DialsOutput out =
            dials_.update(in, dt, tablet_cursor_.s(), cursor_valid, attach, cursor_note);
        if (out.no_anchor) {
            ctx_.overlay.set_message(Overlay::Message::Action,
                                     "sin cursor: no hay dónde poner la nota", kError,
                                     kShortMessageNs);
        }
        for (int i = 0; i < out.count; ++i) {
            const game::NoteOrder& order = out.orders[static_cast<std::size_t>(i)];
            if (!net_.send_note_order(order)) {
                ctx_.overlay.set_message(Overlay::Message::Action,
                                         "la orden no se ha enviado (sin conexión o sin mundo)",
                                         kError, kShortMessageNs);
                continue;
            }
            if (order.kind == game::NoteOrderKind::Corner ||
                order.kind == game::NoteOrderKind::Hazard) {
                tablet_cursor_.note_sent(order.s, net_.notes().revision);
            } else if (order.kind == game::NoteOrderKind::CorrectNote) {
                // Corregir no cambia qué cambios tienen nota: el cursor vuelve al valor por
                // defecto, sin saltarse ninguno (note_sent se saltaría los de antes del ancla).
                tablet_cursor_.use_default();
            }
        }
    }

    // La orientación del mapa (O), el cursor (↑ y ↓ o la cruceta) y el clic del puntero.
    void update_tablet_keys() {
        const bool focused_now = IsWindowFocused();
        // T o Norte: guardar o sacar la tablet; otra pulsación durante la acción la cancela. El
        // host decide qué orden es y en qué paso; aquí solo se manda.
        if (action_pressed(action(CopilotAction::TabletToggle), kCopilotKeyContext) ||
            pad_pressed(action(CopilotAction::TabletToggle), kCopilotKeyContext, pad_pressed_)) {
            if (!net_.send_tablet_order()) {
                ctx_.overlay.set_message(Overlay::Message::Action,
                                         "la orden de la tablet no se ha enviado (sin conexión o "
                                         "sin mundo)",
                                         kError, kShortMessageNs);
            }
        }
        if (action_pressed(action(CopilotAction::MapOrientation), kCopilotKeyContext) ||
            pad_pressed(action(CopilotAction::MapOrientation), kCopilotKeyContext, pad_pressed_)) {
            orientation_ =
                orientation_ == MapOrientation::Axis ? MapOrientation::Ahead : MapOrientation::Axis;
            ctx_.overlay.set_message(
                Overlay::Message::Settings,
                orientation_ == MapOrientation::Axis
                    ? "O: mapa orientado por la carretera"
                    : "O: mapa orientado hacia el punto del eje 40 m por delante",
                kText, kShortMessageNs);
        }
        // Con la tablet guardada o en movimiento, el cursor y el puntero no actúan sobre un mapa
        // que no se ve (el cursor sigue actualizándose, para estar en su sitio al sacarla).
        // Las teclas, con el foco; el mando, con el foco o siempre con dos papeles.
        const bool tablet_shown = !tablet_hidden(net_.tablet());
        const bool focused = focused_now && tablet_shown;
        const bool pad_acts = pad_counts(two_roles_, focused_now) && tablet_shown;
        // Inicio o L3: el cursor vuelve al valor por defecto; con un dial abierto, nada.
        if (cursor_default_requested(
                focused && action_pressed(action(CopilotAction::CursorDefault), kCopilotKeyContext),
                pad_acts && pad_pressed(action(CopilotAction::CursorDefault), kCopilotKeyContext,
                                        pad_pressed_),
                dials_.open())) {
            tablet_cursor_.use_default();
        }
        const bool up =
            (focused && action_down(action(CopilotAction::CursorNext), kCopilotKeyContext)) ||
            (pad_acts && pad_dpad_up_);
        const bool down =
            (focused && action_down(action(CopilotAction::CursorPrevious), kCopilotKeyContext)) ||
            (pad_acts && pad_dpad_down_);
        held_dir_ = cursor_gate_.update(up, down, dials_.open());
        pointer_click_ = pointer_.clicks && IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
        pointer_x_ = static_cast<double>(GetMouseX());
        pointer_y_ = static_cast<double>(GetMouseY());
    }

    // Construye el mundo con el mismo código que el host y sin llamar nunca a step.
    void build_world(const net::WorldInfo& info) {
        CopilotWorld built = build_copilot_world(info);
        if (!built.ok) {
            ctx_.overlay.set_message(Overlay::Message::Car, built.error, kError);
            return;
        }
        world_.reset();
        ctx_.stage_track = nullptr;
        ctx_.stage_overview.reset();
        std::unique_ptr<sim::SimWorld> world = std::move(built.world);
        const sim::WorldDesc& desc = built.desc;
        ctx_.desc = desc;
        ctx_.car = built.car;
        ctx_.mode.set_kind(world->stage() != nullptr ? WorldKind::Stage
                           : desc.test_zone          ? WorldKind::Zone
                                                     : WorldKind::Arena);
        if (ctx_.view >= DemoCamera::camera_view_count(ctx_.mode)) {
            ctx_.view = 0;
        }
        if (world->zone() != nullptr) {
            zone_draw_.build(*world->zone(), false);
        }
        zone_matches_ = built.zone_matches;
        if (!zone_matches_) {
            ctx_.overlay.set_message(
                Overlay::Message::Car,
                "la zona no coincide con la del conductor; se dibuja la recibida", kError,
                kSettingsMessageNs);
        }
        // El tramo se dibuja con el suelo que construye esta ventana (como la zona: «se dibuja la
        // recibida»); el hash del host solo se compara para decir si coincide.
        stage_present_ = world->stage() != nullptr;
        stage_matches_ = built.stage_matches;
        if (stage_present_) {
            std::string error;
            bool loaded = false;
            if (!stage_scene_.prepare(*world->stage(), desc.stage_text, world->stage_ground_hash(),
                                      error, loaded)) {
                ctx_.overlay.set_message(Overlay::Message::Stage, "tramo: no se dibuja: " + error,
                                         kError, kSettingsMessageNs);
            }
            if (!stage_matches_) {
                ctx_.overlay.set_message(
                    Overlay::Message::Stage,
                    "el tramo no coincide con el del conductor; se dibuja el recibido", kError,
                    kSettingsMessageNs);
            }
            ctx_.stage_track = world->stage();
        }
        // Cuerpos de la descripción donde empezaron (sus poses no viajan) y ruedas en su reposo:
        // anclaje, radio y ancho del mundo construido, con la suspensión en equilibrio.
        ScenePoses& p = ctx_.poses;
        p.drawn.resize(static_cast<std::size_t>(world->body_count()));
        for (std::size_t i = 0; i < p.drawn.size(); ++i) {
            p.drawn[i] = to_pose(world->pose(static_cast<int>(i)));
        }
        for (int i = 0; i < sim::kWheelCount; ++i) {
            sim::SimWorld::WheelPose w = world->car_wheel(i);
            w.suspension_length = static_cast<float>(rest_suspension_length(w.attach_y, w.radius));
            w.steer = 0.0f;
            w.rotation = 0.0f;
            p.drawn_wheels[static_cast<std::size_t>(i)] = w;
        }
        p.drawn_car = to_pose(world->car_pose());
        have_last_car_ = false;
        have_sample_ = false;
        extra_ = net::SampledState{}; // el volante del mundo anterior no se queda
        tablet_view_.reset();
        tablet_cursor_.reset();
        cursor_note_i_ = -1;
        changes_.clear();
        if (stage_present_) {
            changes_ = game::direction_changes(ctx_.stage_track->axis());
            tablet_draw_.set_stage(*ctx_.stage_track);
        }
        tablet_drawn_ = false;
        cockpit_ = build_cockpit(built.car);
        generation_ = info.generation;
        world_ = std::move(world);
    }

    // La pose del coche a la hora de ahora (menos el retardo de 100 ms del búfer) y el giro de las
    // ruedas, integrado del avance.
    void update_car(double now_s) {
        if (!world_ || !ctx_.desc.car) {
            return;
        }
        net::Pose sample;
        if (!net_.buffer().sample(now_s, sample, extra_)) {
            return;
        }
        Pose& car = ctx_.poses.drawn_car;
        const Vec3d previous = car.position;
        car.position = {sample.x, sample.y, sample.z};
        car.rotation = {sample.qx, sample.qy, sample.qz, sample.qw};
        if (have_last_car_) {
            const Vec3d forward = rotate(car.rotation, Vec3d{0.0, 0.0, -1.0});
            const double advance = (car.position.x - previous.x) * forward.x +
                                   (car.position.y - previous.y) * forward.y +
                                   (car.position.z - previous.z) * forward.z;
            for (sim::SimWorld::WheelPose& w : ctx_.poses.drawn_wheels) {
                w.rotation = static_cast<float>(
                    wrap_angle(static_cast<double>(w.rotation) +
                               wheel_spin_delta(advance, static_cast<double>(w.radius))));
            }
        }
        have_last_car_ = true;
        have_sample_ = true;
        update_tablet(now_s);
    }

    // La tablet con la `s` y la `t` que manda el host (nunca una proyección propia).
    void update_tablet(double now_s) {
        if (!stage_present_ || ctx_.stage_track == nullptr) {
            return;
        }
        const sim::StageTrack& track = *ctx_.stage_track;
        tablet_view_.update(track, extra_.s, extra_.t, now_s, orientation_);
        const double dt = std::max(0.0, now_s - last_tablet_s_);
        last_tablet_s_ = now_s;
        tablet_cursor_.update(changes_, extra_.s, track.axis().length(), held_dir_, dt,
                              &net_.notes());
        // Un clic del puntero coloca el cursor en el eje más cercano, en lo que se ve.
        // Solo cuenta si la tablet se dibujó en el último fotograma (con la ayuda abierta no).
        if (pointer_click_ && tablet_drawn_) {
            double s = 0.0;
            const double max_px = ctx_.overlay.metrics().px(12.0);
            if (pick_s(track, tablet_draw_.map_view(), extra_.s, pointer_x_, pointer_y_, max_px,
                       s)) {
                tablet_cursor_.place(s, extra_.s, track.axis().length());
            }
        }
    }

    void draw_scene() {
        const Vec3d& origin = ctx_.frame_camera.origin;
        const ScenePoses& p = ctx_.poses;
        if (ctx_.mode.stage) {
            stage_scene_.draw(ctx_.frame_camera.eye, origin,
                              ctx_.view == 2 && ctx_.stage_overview
                                  ? ctx_.stage_overview->draw_distance
                                  : kStageDrawDistance);
        } else if (ctx_.mode.zone) {
            zone_draw_.draw(ctx_.frame_camera.eye, origin);
            for (std::size_t i = 0; i < p.drawn.size(); ++i) {
                draw_box(p.drawn[i], ctx_.desc.bodies[i], body_color(ctx_.desc, i), origin);
            }
        } else {
            for (std::size_t i = 0; i < p.drawn.size(); ++i) {
                draw_box(p.drawn[i], ctx_.desc.bodies[i], body_color(ctx_.desc, i), origin);
                if (i == 0) {
                    draw_floor_grid(ctx_.desc.bodies[0], origin);
                }
            }
            draw_posts(ctx_.desc.bodies[0], origin);
        }
        if (ctx_.desc.car) {
            draw_car(p.drawn_car, ctx_.car, p.drawn_wheels, origin);
        }
        if (ctx_.view == 0 && !cockpit_.empty()) {
            // Interior del conductor con lo que llega por la red: volante y pantalla.
            const CopilotCockpit c = copilot_cockpit(extra_, ctx_.car);
            cockpit_frame_ = cockpit_;
            append_steering_wheel(cockpit_frame_, ctx_.car, c.wheel_angle);
            append_display(cockpit_frame_, ctx_.car, c.display);
            draw_cockpit(cockpit_frame_, p.drawn_car, origin);
        }
    }

    void draw(double now_s, PerfCounter& perf, const FramePacer& pacer,
              const FixedStepClock& clock) {
        if (world_) {
            camera_.update(ctx_);
        }
        BeginDrawing();
        perf.begin_render();
        ClearBackground(kSky);
        if (world_) {
            BeginMode3D(ctx_.frame_camera.camera);
            draw_scene();
            EndMode3D();
        }
        Overlay& overlay = ctx_.overlay;
        overlay.begin(GetScreenWidth(), GetScreenHeight());
        const UiRect& indicator = overlay.rect(Layer::Indicator);
        const bool connected = net_.stats().connected;
        std::string status(net_.status());
        if (connected && !world_) {
            status += ", esperando el mundo";
        }
        // El aviso de red va a esta capa (la tablet no tiene sitio libre), nunca al salpicadero.
        if (notice_.show) {
            const net::LinkQuality& q = net_.buffer_info().quality;
            status += " · " + link_notice_text(q.arrival_sigma_s, q.loss);
        }
        overlay.text_fit(Layer::Indicator, indicator.x, indicator.y, status,
                         connected && !notice_.show ? kStrong : kError);
        const UiRect& hint = overlay.rect(Layer::HelpHint);
        overlay.text(Layer::HelpHint, hint.x, hint.y, layer_samples(Layer::HelpHint)[0], kDim);
        tablet_drawn_ = false;
        if (help_page_ >= 0) {
            draw_help();
        } else {
            // La tablet va debajo de F3 y de F1 (que se dibujan encima, con su fondo).
            const bool tablet_away = tablet_hidden(net_.tablet());
            if (tablet_away) {
                draw_tablet_ring(now_s);
            }
            if (!tablet_away && stage_present_ && have_sample_ && tablet_view_.initialized() &&
                ctx_.stage_track != nullptr) {
                tablet_draw_.draw(overlay, *ctx_.stage_track, tablet_view_, tablet_cursor_,
                                  changes_, orientation_, cursor_note_i_ >= 0);
                tablet_drawn_ = true;
                const std::int64_t now = now_ns();
                tablet_cost_.add(now,
                                 tablet_draw_.last_geometry_ns() + tablet_draw_.last_draw_ns());
                if (now - last_tablet_publish_ns_ >= PerfStats::kPeriodNs) {
                    tablet_cost_.publish(now);
                    last_tablet_publish_ns_ = now;
                }
            }
            if (!tablet_away && stage_present_ && have_sample_ && tablet_view_.initialized()) {
                // Los diales, junto a la tablet; su coste entra en «CPU tablet».
                dials_draw_.draw(overlay, dials_geometry_, dials_.view(), net_.notes(), extra_.s,
                                 now_s, cursor_note_i_);
                const std::int64_t now = now_ns();
                tablet_cost_.add(now, dials_draw_.last_draw_ns());
            } else {
                dials_draw_.forget_arrival(); // lo que entre con la tablet guardada no destella
            }
            perf.set_tablet(&tablet_cost_);
            if (debug_.visible()) {
                draw_debug(now_s);
            }
            perf.draw(pacer, clock, false, GetScreenWidth(), GetScreenHeight(), overlay);
        }
        overlay.draw_messages();
        perf.end_render();
        EndDrawing();
        perf.end_present();
    }

    // Con la tablet guardada (o en movimiento): sin mapa, perfil ni diales, solo el anillo de la
    // acción en el sitio de la tablet, con el paso estimado del host contra el inicio y el fin
    // que manda.
    void draw_tablet_ring(double now_s) {
        Overlay& overlay = ctx_.overlay;
        const UiRect& r = overlay.rect(Layer::Tablet);
        const net::TabletState& tablet = net_.tablet();
        const TabletRing ring = tablet_ring(
            tablet, tablet_ring_step(net_.buffer().stats(now_s).host_step,
                                     net_.buffer().newest_step(), net_.buffer_info().delay_steps));
        const float outer = 0.5f * static_cast<float>(std::min(r.w, r.h)) * 0.4f;
        const float inner = outer * 0.8f;
        const Vector2 center{static_cast<float>(r.x) + 0.5f * static_cast<float>(r.w),
                             static_cast<float>(r.y) + 0.5f * static_cast<float>(r.h)};
        if (ring.visible) {
            DrawRing(center, inner, outer, 0.0f, 360.0f, 48, Color{60, 64, 72, 215});
            DrawRing(center, inner, outer, -90.0f, -90.0f + 360.0f * ring.fraction, 48, kStrong);
        }
        const std::string label = tablet_ring_label(tablet);
        const int width = text_width(label, overlay.metrics().font);
        const int x = width <= r.w ? r.x + (r.w - width) / 2 : r.x;
        const int y = static_cast<int>(center.y + outer) + overlay.metrics().line;
        overlay.text_fit(Layer::Tablet, x, y, label, kText);
    }

    void draw_help() {
        Overlay& overlay = ctx_.overlay;
        const ScreenLayout& layout = overlay.layout();
        const HelpGrid& grid = layout.help;
        const std::span<const KeyBinding> table = help_table(ScreenKind::Copilot);
        overlay.panel(Layer::Help, kPanelBackground);
        const int x0 = overlay.content_x(Layer::Help);
        const int y0 = overlay.content_y(Layer::Help);
        const int page = std::min(help_page_, grid.pages - 1);
        // Los nombres de los botones, los de la familia del mando de este papel (sin mando, Xbox).
        const char* type = gamepads_.active_type();
        const PadFamily family = pad_family_from_type(type);
        overlay.text(Layer::Help, x0, y0, help_title(page, grid.pages), kDim);
        for (const HelpCell& cell : grid.cells) {
            if (cell.page != page) {
                continue;
            }
            const int x = x0 + cell.column * (grid.column_width + grid.column_gap);
            const int y = y0 + cell.row * layout.m.line;
            if (cell.binding < 0) {
                overlay.text(Layer::Help, x, y, key_block_name(cell.block), kTitle);
                continue;
            }
            const KeyBinding& b = table[static_cast<std::size_t>(cell.binding)];
            overlay.text(Layer::Help, x, y, binding_label_short(b, family, type), kText);
            overlay.text(Layer::Help, x + grid.text_x, y, b.text, kText);
        }
    }

    void draw_debug(double now_s) {
        DebugText text;
        const auto line = [&text](const std::string& s, Color color = kText) {
            text.add(s, color);
        };
        const net::LinkStats link = net_.stats();
        const net::BufferStats buffer = net_.buffer().stats(now_s);
        const net::BufferInfo& info = net_.buffer_info();
        text.block();
        line(TextFormat("estado: %s", std::string(net_.status()).c_str()));
        // La «variación» de ENet es una desviación media suavizada del RTT, no σ.
        line(TextFormat("RTT: %.1f ms (var. %.1f ms)   estados: %llu", link.rtt_s * 1000.0,
                        link.rtt_variance_s * 1000.0,
                        static_cast<unsigned long long>(link.received)));
        // σ y retraso medio de la llegada (ventana de 5 s): el retraso es sobre el paquete más
        // rápido, no la latencia (sin reloj compartido no se puede medir).
        line(info.quality.valid
                 ? TextFormat("llegada: σ %.1f ms, retraso %.1f ms, pérdida %.1f %%",
                              info.quality.arrival_sigma_s * 1000.0,
                              info.quality.arrival_mean_s * 1000.0, info.quality.loss * 100.0)
                 : "llegada: sin medida todavía");
        line(TextFormat("perdidos: %llu   tardíos: %llu",
                        static_cast<unsigned long long>(buffer.missing),
                        static_cast<unsigned long long>(buffer.late)));
        line(TextFormat("búfer: %.0f ms (objetivo %.0f ms, %s)", info.delay_s * 1000.0,
                        info.target_s * 1000.0, buffer_mode_name(info.mode)));
        line(TextFormat("edad del último estado: %.1f ms   extrapola: %s", buffer.delay_s * 1000.0,
                        buffer.extrapolating ? "sí" : "no"));
        text.block();
        line(TextFormat("paso del host: %u   mundo: %d", buffer.host_step,
                        world_ ? static_cast<int>(generation_) : -1));
        line(!world_         ? "zona: sin mundo"
             : zone_matches_ ? "zona: coincide con la del conductor"
                             : "zona: no coincide con la del conductor",
             zone_matches_ || !world_ ? kText : kError);
        if (stage_present_) {
            line(stage_matches_ ? "tramo: hash OK" : "tramo: distinto",
                 stage_matches_ ? kText : kError);
        }
        text.block();
        line(TextFormat("red simulada: %s", std::string(simulated_net_name(level_)).c_str()));
        // El mando de este papel (el número es la posición en el orden de platform/pad_roles).
        if (gamepads_.active_name() != nullptr) {
            line(gamepads_.position() > 0
                     ? TextFormat("mando %d: %s (%s)", gamepads_.position(),
                                  gamepads_.active_name(), gamepads_.active_type())
                     : TextFormat("mando: %s (%s)", gamepads_.active_name(),
                                  gamepads_.active_type()));
        } else {
            line(two_roles_ ? "mando: sin mando asignado" : "mando: ninguno activo");
        }
        line(TextFormat("mandos conectados: %d", gamepads_.connected()));
        line(TextFormat("cámara: %s", ctx_.view == 0   ? "asiento"
                                      : ctx_.view == 1 ? "persecución"
                                      : ctx_.mode.stage
                                          ? (ctx_.view == 2 ? "todo el tramo" : "fija")
                                      : ctx_.mode.zone ? "toda la zona"
                                                       : "fija"));
        debug_.draw(ctx_.overlay, text, now_s);
    }

    DemoContext ctx_;
    DemoCamera camera_;
    ZoneDraw zone_draw_;
    StageScene stage_scene_;
    net::Copilot net_;
    std::unique_ptr<sim::SimWorld> world_;
    std::int64_t start_ns_ = 0;
    std::string last_status_;
    std::uint8_t generation_ = 0;
    bool zone_matches_ = true;
    bool stage_present_ = false; // el mundo recibido tiene tramo
    bool stage_matches_ = true;  // y su suelo es el del host (stage_ground_hash)
    bool have_last_car_ = false;
    net::SampledState extra_;
    std::vector<CockpitTri> cockpit_;       // interior fijo, al construir el mundo
    std::vector<CockpitTri> cockpit_frame_; // el del fotograma (se reutiliza)
    Gamepads gamepads_;
    bool two_roles_ = false;    // el conductor está en este PC: el mando se lee sin el foco
    PlayerSettings settings_;   // ajustes.txt, solo leído
    bool connected_ok_ = false; // connect devolvió true
    bool ever_connected_ = false;
    bool hint_shown_ = false;
    double connect_s_ = 0.0; // el reloj de update_and_draw cuando se abrió el socket (≈ 0)
    LinkNotice link_notice_;
    LinkNoticeState notice_;
    CursorCapture cursor_;
    double last_look_s_ = 0.0;
    DebugPanel debug_;
    int help_page_ = -1;
    SimulatedNet level_ = SimulatedNet::Off;
    // La tablet (lote 6). Guardada o en movimiento la dice el host (net_.tablet()).
    bool have_sample_ = false;  // ya llegó un estado del mundo actual
    bool tablet_drawn_ = false; // la tablet se dibujó en el último fotograma (vale el clic)
    TabletView tablet_view_;
    TabletCursor tablet_cursor_;
    int cursor_note_i_ = -1; // índice en net_.notes() de la nota del cursor, o −1
    TabletDraw tablet_draw_;
    std::vector<game::DirectionChange> changes_;
    MapOrientation orientation_ = kDefaultMapOrientation;
    CopilotDials dials_;
    PadDialMapper pad_dials_;
    MouseDialMapper mouse_dials_;
    DialsGeometry dials_geometry_;
    DialsDraw dials_draw_;
    double last_dials_s_ = 0.0;
    KeyDialFilter key_filter_;
    CursorHoldGate cursor_gate_;
    PerfChannel tablet_cost_;
    std::int64_t last_tablet_publish_ns_ = 0;
    double last_tablet_s_ = 0.0;
    PointerFrame pointer_;
    std::uint32_t pad_pressed_ = 0; // los botones pulsados en la última lectura, con el foco
    bool pad_dpad_up_ = false;
    bool pad_dpad_down_ = false;
    net::TabletState tablet_seen_; // el estado de la tablet del fotograma anterior
    int held_dir_ = 0;
    bool pointer_click_ = false;
    double pointer_x_ = 0.0;
    double pointer_y_ = 0.0;
};

} // namespace

int run_copilot(const CopilotArgs& args) {
    // Siempre encima de la ventana del juego (hay que pedirlo antes de abrir la ventana).
    SetConfigFlags(FLAG_WINDOW_TOPMOST);
    Window window(args.width, args.height, "Rally Coop · copiloto");
    place_window(args.width, args.height);
    FramePacer pacer;
    FixedStepClock clock;
    PerfCounter perf;
    CopilotApp app(args);
    while (!window.should_close()) {
        const std::int64_t frame_ns = pacer.begin_frame();
        perf.begin_frame(frame_ns, pacer.last_wait_ns());
        perf.record_steps(frame_ns, FrameSteps{});
        window.handle_keys(kCopilotKeyContext);
        app.update_and_draw(perf, pacer, clock);
    }
    return 0;
}

} // namespace rally::platform
