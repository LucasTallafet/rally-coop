#include "platform/demo_world.h"

#include "game/direction_changes.h"
#include "net/protocol.h"
#include "platform/camera_space.h"
#include "platform/demo_common.h"
#include "platform/demo_profile_keys.h"
#include "platform/demo_world_keys.h"
#include "platform/fixed_step_clock.h"
#include "platform/key_effects.h"
#include "platform/keys_raylib.h"
#include "platform/marks.h"
#include "platform/pad_controls.h"
#include "platform/scene_draw.h"
#include "platform/stage_draw.h"
#include "platform/stage_hud.h"
#include "platform/utf8_args.h"
#include "platform/wheel_spin.h"
#include "platform/world_desc.h"
#include "sim/check.h"
#include "sim/demo_world.h"

#include <raylib.h>
#include <raymath.h>
#include <rlgl.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <ctime>
#include <filesystem>
#include <string_view>
#include <utility>

namespace rally::platform {

using namespace demo;

namespace {

// La meta del tramo se queda en pantalla más que un suceso.
constexpr std::int64_t kStageFinishMessageNs = 30'000'000'000;

// Configuraciones de prueba de la fase 2 (tarea 2.6), en el orden de F8.
constexpr std::array<std::string_view, 4> kCarConfigs = {
    "mid_awd_turbo.car", "front_awd_turbo_5cyl.car", "front_rwd_na.car",
    "front_awd_turbo_groupa.car"};

Pose to_pose(const sim::BodyPose& body) {
    Pose pose;
    pose.position = {body.x, body.y, body.z};
    pose.rotation = {body.qx, body.qy, body.qz, body.qw};
    return pose;
}

// Rueda interpolada entre dos pasos (el giro, por el camino corto).
sim::SimWorld::WheelPose interpolate_wheel(const sim::SimWorld::WheelPose& a,
                                           const sim::SimWorld::WheelPose& b, double alpha) {
    sim::SimWorld::WheelPose w = b;
    const auto lerp = [alpha](float x, float y) { return static_cast<float>(x + (y - x) * alpha); };
    w.suspension_length = lerp(a.suspension_length, b.suspension_length);
    w.steer = lerp(a.steer, b.steer);
    w.rotation = static_cast<float>(a.rotation + wrap_angle(b.rotation - a.rotation) * alpha);
    return w;
}

} // namespace

bool read_golden_recording(const std::string& path, io::Recording& recording, std::string& error) {
    std::string bytes;
    if (!io::read_file(path, bytes, error)) {
        return false;
    }
    io::ParseResult parsed = io::parse(bytes);
    if (!parsed.ok) {
        error = parsed.error;
        return false;
    }
    sim::WorldDesc desc;
    if (!io::parse_world(parsed.recording.header.world, desc, error,
                         parsed.recording.header.format_version)) {
        return false;
    }
    if (!desc.car) {
        error = "la grabación no tiene coche";
        return false;
    }
    const sim::CarParseResult car =
        sim::parse_car(parsed.recording.header.car_text, sim::CarKeys::Sim);
    if (!car.ok) {
        error = "coche de la grabación: " + car.error;
        return false;
    }
    recording = std::move(parsed.recording);
    return true;
}

std::string search_start_dir() {
    // En UTF-8 (GetApplicationDirectory da la página de códigos ANSI); solo para buscar.
    const std::string folder = exe_folder_utf8();
    return folder.empty() ? std::string(GetApplicationDirectory()) : folder;
}

std::string find_data_file(const std::string& relative) {
    return find_upwards(search_start_dir(), relative);
}

std::string resolve_data_arg(const std::string& arg) {
    return resolve_data_path(arg, search_start_dir());
}

std::string default_car_path() { return find_data_file("data/cars/mid_awd_turbo.car"); }

DemoWorld::DemoWorld(DemoContext& ctx, std::string car_path) : ctx_(ctx) {
    ctx.car_path = std::move(car_path);
    ctx.recording = &recording_;
    ctx.zone_draw = &zone_draw_;
    ctx.stage_scene = &stage_scene_;
    static std::string message; // vive hasta el abort
    message = "no se puede leer el coche '" + ctx.car_path +
              "': " + missing_path_message(ctx.car_path, search_start_dir()) +
              " (por defecto se busca data/cars/mid_awd_turbo.car desde la carpeta del exe "
              "hacia arriba; o --car <archivo>)";
    std::string error;
    RALLY_CHECK(!ctx.car_path.empty() && io::read_file(ctx.car_path, car_text_, error),
                message.c_str());
    ctx.car = sim::load_car_or_abort(car_text_, ctx.car_path, sim::CarKeys::Full);
    load_settings(ctx);
    base_settings_ = ctx.settings;
    // Acciones del copiloto (tarea 2.9): data/game/actions.txt, buscado como el coche. Si no está,
    // el juego sigue sin acciones (la orden de la tablet lo dice); si tiene un error, aborta con su
    // línea.
    const std::string actions_path = find_data_file("data/game/actions.txt");
    std::string actions_text;
    if (!actions_path.empty() && io::read_file(actions_path, actions_text, error)) {
        actions_.load(actions_text);
    }
    ctx.actions = &actions_;
}

DemoWorld::DemoWorld(DemoContext& ctx, const io::Recording& recording) : ctx_(ctx) {
    ctx.car_path = ctx.golden->recording;
    ctx.recording = &recording_;
    ctx.zone_draw = &zone_draw_;
    ctx.stage_scene = &stage_scene_;
    // Comprobados en read_golden_recording.
    std::string error;
    io::parse_world(recording.header.world, ctx.desc, error, recording.header.format_version);
    car_text_ = recording.header.car_text;
    ctx.car = sim::parse_car(car_text_, sim::CarKeys::Sim).car;
    ctx.desc.car_data = ctx.car;
    ctx.mode.set_kind(!ctx.desc.stage_text.empty() ? WorldKind::Stage
                      : ctx.desc.test_zone         ? WorldKind::Zone
                                                   : WorldKind::Arena);
    if (ctx.mode.stage) {
        // El nombre del tramo para el indicador (el texto ya lo validó read_golden_recording).
        ctx.stage.set_text(ctx.desc.stage_text, error);
    }
    ctx.mode.blind_surface = ctx.desc.blind_surface;
    ctx.mode.road_surface = ctx.desc.road_surface;
    // Lo que se ve de los ajustes que van en la descripción (la caja en el indicador).
    ctx.settings.steer_assist = ctx.desc.aids.steer_assist;
    ctx.settings.sequential = ctx.desc.aids.gearbox == sim::GearboxMode::Sequential;
    ctx.settings.abs = ctx.desc.aids.abs;
    ctx.settings.traction = ctx.desc.aids.traction;
    ctx.settings.suspension = ctx.desc.aids.suspension;
}

DemoWorld::~DemoWorld() {
    notes_.close();
    if (ctx_.settings_saver.dirty()) {
        save_settings(ctx_);
    }
    if (ctx_.world) {
        recording_.finish(*ctx_.world, actions_.timeline_hash());
    }
}

void DemoWorld::load_settings(DemoContext& ctx) {
    settings_path_ = std::string(GetApplicationDirectory()) + std::string(kSettingsFileName);
    std::error_code missing;
    if (!std::filesystem::exists(utf8_path(settings_path_), missing)) {
        return; // se crea en el primer guardado
    }
    std::string text;
    std::string error;
    if (!io::read_file(settings_path_, text, error)) {
        ctx.overlay.set_message(Overlay::Message::Settings, "ajustes.txt: " + error, kError,
                                kSettingsMessageNs);
        return;
    }
    std::vector<SettingsWarning> warnings;
    ctx.settings = parse_settings(text, warnings);
    if (!warnings.empty()) {
        std::string message = "ajustes.txt:";
        for (const SettingsWarning& w : warnings) {
            message += " línea " + std::to_string(w.line) + ", " + w.message + ";";
        }
        message.pop_back();
        ctx.overlay.set_message(Overlay::Message::Settings, std::move(message), kError,
                                kSettingsMessageNs);
    }
}

void DemoWorld::save_settings(DemoContext& ctx) {
    std::string error;
    // Con perfiles, lo que fija un perfil no se guarda: Lucas conserva sus ajustes de siempre.
    const PlayerSettings to_save =
        ctx.profiles.active() ? settings_for_saving(ctx.settings, base_settings_) : ctx.settings;
    if (!save_settings_file(settings_path_, to_save, InstanceRole::Host, error)) {
        ctx.overlay.set_message(Overlay::Message::Settings,
                                "ajustes.txt no se ha guardado: " + error, kError,
                                kSettingsMessageNs);
    }
    ctx.settings_saver.saved();
}

void DemoWorld::describe(DemoContext& ctx) const {
    ctx.desc = describe_world(ctx.mode, ctx.stage, ctx.car, ctx.settings);
}

void DemoWorld::reset(DemoContext& ctx) {
    if (ctx.world) {
        recording_.finish(*ctx.world, actions_.timeline_hash());
    }
    const std::chrono::steady_clock::time_point built_from = std::chrono::steady_clock::now();
    ctx.world = std::make_unique<sim::SimWorld>();
    ctx.world->build(ctx.desc);
    ctx.world->seal();
    ctx.world->set_telemetry(true);
    if (ctx.world->stage() != nullptr) {
        TraceLog(
            LOG_INFO, "tramo: mundo construido en %.0f ms",
            std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - built_from)
                .count());
    }
    // La máquina de acciones empieza con el mundo y con su grabación (paso 0 de las dos).
    actions_.start(*ctx.world);
    if (ctx.world->zone() != nullptr) {
        zone_draw_.build(*ctx.world->zone(), ctx.mode.blind);
    }
    // Tramo: las mallas se construyen una vez por tramo (no en cada mundo nuevo) y los contadores
    // de los mensajes empiezan de cero.
    ctx.stage_track = ctx.world->stage();
    ctx.stage_overview.reset();
    stage_events_.reset();
    if (ctx.world->stage() != nullptr) {
        prepare_stage(ctx);
    }
    if (ctx.golden == nullptr) {
        recording_.start(ctx.desc, *ctx.world, car_text_, recording_settings_text(ctx.settings),
                         actions_.text(), profile_tag(ctx));
    }
    // Las notas del copiloto empiezan con el mundo; su registro (junto a las grabaciones, con el
    // nombre de la de la partida) se abre con la primera orden.
    if (ctx.world->stage() != nullptr) {
        notes_.start_stage(ctx.world->stage()->axis().length(),
                           game::direction_changes(ctx.world->stage()->axis()), ctx.stage.name,
                           recording_.sibling_path("-notas.csv"));
        // El copiloto bot: uno por mundo de tramo (el plan se calcula aquí, una vez); siempre
        // corre y solo su salida se condiciona (docs/02 §10). Sin bot con --golden.
        if (ctx.golden == nullptr) {
            notes_.attach_bot(ctx.world->stage()->axis());
        }
    } else {
        notes_.start_without_stage();
    }
    ctx.note_queue = ctx.world->stage() != nullptr ? &notes_.queue() : nullptr;
    ctx.shift_up_presses = 0;
    ctx.shift_down_presses = 0;
    ctx.reset_presses = 0;
    reset_presses_seen_ = 0;
    publish_world(ctx);
    read_poses(ctx);
    ctx.poses.previous = ctx.poses.current;
    ctx.poses.previous_car = ctx.poses.current_car;
    ctx.poses.previous_wheels = ctx.poses.current_wheels;
}

void DemoWorld::prepare_stage(DemoContext& ctx) {
    using Clock = std::chrono::steady_clock;
    const Clock::time_point begin = Clock::now();
    std::string error;
    bool loaded = false;
    const bool ok = stage_scene_.prepare(*ctx.world->stage(), ctx.desc.stage_text,
                                         ctx.world->stage_ground_hash(), error, loaded);
    const double ms = std::chrono::duration<double, std::milli>(Clock::now() - begin).count();
    if (loaded) {
        TraceLog(LOG_INFO, "tramo: dibujo construido en %.0f ms", ms);
    }
    if (ctx.golden != nullptr) {
        return; // la captura de referencia no lleva mensajes con tiempos
    }
    if (!ok) {
        // Sin tramo dibujado, pero el juego sigue: la física es la buena.
        ctx.overlay.set_message(Overlay::Message::Stage, "tramo: no se dibuja: " + error, kError,
                                kSettingsMessageNs);
    } else if (loaded) {
        ctx.overlay.set_message(Overlay::Message::Stage,
                                "tramo " + ctx.stage.name + " cargado (dibujo " +
                                    std::to_string(static_cast<int>(ms + 0.5)) + " ms)",
                                kText, kShortMessageNs);
    }
}

void DemoWorld::read_poses(DemoContext& ctx) {
    ScenePoses& p = ctx.poses;
    p.current.resize(static_cast<std::size_t>(ctx.world->body_count()));
    for (std::size_t i = 0; i < p.current.size(); ++i) {
        p.current[i] = to_pose(ctx.world->pose(static_cast<int>(i)));
    }
    p.current_car = to_pose(ctx.world->car_pose());
    for (int i = 0; i < sim::kWheelCount; ++i) {
        p.current_wheels[static_cast<std::size_t>(i)] = ctx.world->car_wheel(i);
    }
}

void DemoWorld::prepare_steps(DemoContext& ctx, int count) {
    if (!ctx.paused) {
        recording_.prepare(count);
    }
}

void DemoWorld::step(DemoContext& ctx, const sim::SimInput& input) {
    ctx.world->step(input);
    if (ctx.golden == nullptr) {
        recording_.record(input);
        actions_.advance(*ctx.world);
        // El bot de las notas, una vez por paso y con los datos de ese paso (el paso, la `s` y la
        // velocidad de la simulación; nunca el fotograma ni la `s` interpolada).
        if (const sim::StageRunState* run = ctx.world->stage_run(); run != nullptr) {
            const sim::CarTelemetry& t = ctx.world->telemetry();
            notes_.bot_step(static_cast<std::uint64_t>(t.step), run->s,
                            static_cast<double>(t.speed));
        }
    }
    const std::uint16_t pressed = ctx.world->controls().pressed;
    ctx.shift_up_presses += (pressed & sim::kButtonShiftUp) != 0 ? 1 : 0;
    ctx.shift_down_presses += (pressed & sim::kButtonShiftDown) != 0 ? 1 : 0;
    ctx.reset_presses += (pressed & sim::kButtonReset) != 0 ? 1 : 0;
    ScenePoses& p = ctx.poses;
    p.previous.swap(p.current);
    p.previous_car = p.current_car;
    p.previous_wheels = p.current_wheels;
    read_poses(ctx);
}

void DemoWorld::handle_keys(DemoContext& ctx, FramePacer& /*pacer*/, PerfCounter& /*perf*/) {
    const std::uint8_t context = ctx.frame_key_context;
    if (action_pressed(action(WorldAction::ReloadCar), context)) {
        reload_car(ctx);
    }
    if (action_pressed(action(WorldAction::ResetWorld), context)) {
        ctx.rebuild = std::max(ctx.rebuild, Rebuild::Reset);
    }
    if (action_pressed(action(WorldAction::SteerAssist), context)) {
        // Cambia la simulación: mundo nuevo y otra grabación.
        toggle_steer_assist(ctx.settings);
        ctx.settings_saver.changed(now_ns());
        ctx.rebuild = Rebuild::Describe;
        ctx.overlay.set_message(Overlay::Message::Settings,
                                ctx.settings.steer_assist ? "F6: ayuda de dirección activada"
                                                          : "F6: ayuda de dirección desactivada",
                                kText, kShortMessageNs);
    }
    if (action_pressed(action(WorldAction::Gearbox), context)) {
        // Cambia la simulación: mundo nuevo y otra grabación.
        toggle_gearbox(ctx.settings);
        ctx.settings_saver.changed(now_ns());
        ctx.rebuild = Rebuild::Describe;
        ctx.overlay.set_message(Overlay::Message::Settings,
                                ctx.settings.sequential ? "F2: caja secuencial (Q/E: bajar y subir)"
                                                        : "F2: caja automática",
                                kText, kShortMessageNs);
    }
    if (action_pressed(action(WorldAction::NextCar), context)) {
        next_car(ctx);
    }
    if (action_pressed(action(WorldAction::SteerDevice), context)) {
        // No es de la simulación: ni reconstruye el mundo ni cambia la grabación en curso.
        ctx.settings.steer_device = ctx.settings.steer_device == SteerDevice::Mouse
                                        ? SteerDevice::Keyboard
                                        : SteerDevice::Mouse;
        ctx.settings_saver.changed(now_ns());
        ctx.overlay.set_message(Overlay::Message::Settings,
                                ctx.settings.steer_device == SteerDevice::Mouse
                                    ? "F7: dirección con ratón (X o botón central: recentrar)"
                                    : "F7: dirección con teclado",
                                kText, kShortMessageNs);
    }
    // Sensibilidad del stick (tarea 2.8): no es de la simulación, ni reconstruye el mundo ni
    // cambia la grabación en curso (su cabecera guarda el valor con el que empezó).
    for (const int dir : {-1, 1}) {
        const ActionRef key =
            action(dir < 0 ? WorldAction::SensitivityDown : WorldAction::SensitivityUp);
        if (!action_pressed_repeat(key, context)) {
            continue;
        }
        step_sensitivity(ctx.settings, dir);
        ctx.settings_saver.changed(now_ns());
        ctx.overlay.set_message(Overlay::Message::Settings,
                                "4/5: sensibilidad del stick " +
                                    std::to_string(ctx.settings.steer_sensitivity_pct) + " %",
                                kText, kShortMessageNs);
    }
    handle_aid_keys(ctx, context);
    handle_profile_keys(ctx, context);
    if (action_pressed(action(WorldAction::BotCopilot), context)) {
        notes_.set_bot_enabled(!notes_.bot_enabled());
        ctx.overlay.set_message(Overlay::Message::Action,
                                notes_.bot_enabled() ? "F: copiloto bot encendido (cola vaciada)"
                                                     : "F: copiloto bot apagado",
                                kText, kShortMessageNs);
    }
    if (action_pressed(action(WorldAction::Mark), context) ||
        pad_pressed(action(WorldAction::Mark), context, ctx.pad_pressed)) {
        mark_moment(ctx);
    }
    // Guardado diferido de los ajustes: no en cada repetición de una tecla mantenida.
    if (ctx.settings_saver.due(now_ns())) {
        save_settings(ctx);
    }
}

void DemoWorld::mark_moment(DemoContext& ctx) {
    if (ctx.golden != nullptr || !ctx.world) {
        return; // sin grabación no hay marca
    }
    // Todo del último paso simulado, nunca de la pose interpolada del dibujo.
    const sim::CarTelemetry& telemetry = ctx.world->telemetry();
    MarkInput input;
    input.step = static_cast<std::uint64_t>(telemetry.step);
    input.speed_mps = static_cast<double>(telemetry.speed);
    input.profile = recording_.profile_name();
    if (const sim::StageRunState* run = ctx.world->stage_run(); run != nullptr) {
        input.in_stage = true;
        input.s = run->s;
        input.t = run->t;
    }
    int number = 0;
    std::string error;
    switch (recording_.mark(input, number, error)) {
    case MarkOutcome::Written:
        ctx.overlay.set_message(Overlay::Message::Mark, "marca " + std::to_string(number), kText,
                                kMarkMessageNs);
        ++ctx.mark_beeps;
        break;
    case MarkOutcome::NoSteps:
        ctx.overlay.set_message(Overlay::Message::Mark, "marca: aún no hay pasos simulados", kError,
                                kMarkMessageNs);
        break;
    case MarkOutcome::NoFile:
        break;
    case MarkOutcome::Error:
        ctx.overlay.set_message(Overlay::Message::Mark, "marca: ERROR: " + error, kError,
                                kShortMessageNs);
        break;
    }
}

void DemoWorld::handle_aid_keys(DemoContext& ctx, std::uint8_t context) {
    // ABS, control de tracción y suspensión (tarea 2.8): cambian la simulación, así que como F6
    // y F2 reconstruyen el mundo y empiezan otra grabación.
    const auto changed = [&ctx](std::string message) {
        ctx.settings_saver.changed(now_ns());
        ctx.rebuild = Rebuild::Describe;
        ctx.overlay.set_message(Overlay::Message::Settings, std::move(message), kText,
                                kShortMessageNs);
    };
    if (action_pressed(action(WorldAction::Abs), context)) {
        toggle_abs(ctx.settings);
        changed(ctx.settings.abs ? "1: ABS activado" : "1: ABS desactivado");
    }
    if (action_pressed(action(WorldAction::TractionControl), context)) {
        cycle_traction(ctx.settings);
        changed("2: control de tracción " + std::string(traction_name(ctx.settings.traction)));
    }
    if (action_pressed(action(WorldAction::Suspension), context)) {
        cycle_suspension(ctx.settings);
        changed("3: suspensión " + std::string(suspension_name(ctx.settings.suspension)));
    }
}

PlayState DemoWorld::play_state(const DemoContext& ctx) const {
    PlayState state;
    state.settings = ctx.settings;
    state.mode = ctx.mode;
    state.stage = ctx.stage;
    state.car_path = ctx.car_path;
    state.car_text = car_text_;
    state.car = ctx.car;
    state.bot = notes_.bot_enabled();
    return state;
}

bool DemoWorld::apply_profile_index(DemoContext& ctx, int index) {
    ProfileRun& run = ctx.profiles;
    const Profile& profile = run.set.profiles[static_cast<std::size_t>(index)];
    // El índice avanza aunque el perfil no se pueda aplicar: así Lucas puede pasarlo.
    run.index = index;
    run.banner_until_ns = now_ns() + kProfileBannerNs;
    PlayState state = play_state(ctx);
    const ProfileApplied applied = apply_profile(profile, state, search_start_dir());
    if (!applied.ok) {
        const std::string text = profile_label(index, static_cast<int>(run.set.profiles.size()),
                                               profile, false, ctx.mode.config_hidden()) +
                                 ": no se aplica: " + applied.error;
        ctx.overlay.set_message(Overlay::Message::Settings, text, kError, kSettingsMessageNs);
        TraceLog(LOG_WARNING, "perfiles: %s", text.c_str());
        return false;
    }
    ctx.settings = state.settings;
    ctx.mode = state.mode;
    ctx.stage = std::move(state.stage);
    ctx.car_path = state.car_path;
    car_text_ = std::move(state.car_text);
    ctx.car = state.car;
    if (state.bot != notes_.bot_enabled()) {
        notes_.set_bot_enabled(state.bot);
    }
    ctx.view = 0;
    // Una sola reconstrucción por perfil, aunque cambien varias cosas (y una grabación nueva).
    ctx.rebuild = std::max(ctx.rebuild, applied.rebuild);
    run.applied_index = index;
    run.snapshot =
        take_snapshot(ctx.settings, ctx.mode, ctx.stage, ctx.car_path, notes_.bot_enabled());
    return true;
}

void DemoWorld::start_profiles(DemoContext& ctx, const std::string& folder_arg) {
    ProfileSet set;
    std::string error;
    if (!load_profiles(folder_arg, search_start_dir(), set, error)) {
        ctx.overlay.set_message(Overlay::Message::Settings, "perfiles: " + error, kError,
                                kSettingsMessageNs);
        TraceLog(LOG_WARNING, "perfiles: error: %s", error.c_str());
        return;
    }
    for (const Profile& profile : set.profiles) {
        if (!profile.error.empty()) {
            TraceLog(LOG_WARNING, "perfiles: %s", profile.error.c_str());
        }
    }
    ctx.profiles.set = std::move(set);
    ctx.profiles.base = base_settings_;
    ctx.profiles.index = 0;
    const auto begin = std::chrono::steady_clock::now();
    if (apply_profile_index(ctx, 0)) {
        TraceLog(LOG_INFO, "perfiles: %s (%d) · perfil 1/%d %s · coche %s (aplicado en %.0f ms)",
                 ctx.profiles.set.folder.c_str(),
                 static_cast<int>(ctx.profiles.set.profiles.size()),
                 static_cast<int>(ctx.profiles.set.profiles.size()),
                 ctx.profiles.selected().name.c_str(), ctx.car_path.c_str(),
                 std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - begin)
                     .count());
    }
}

void DemoWorld::handle_profile_keys(DemoContext& ctx, std::uint8_t context) {
    for (const int dir : {-1, 1}) {
        const ActionRef key = action(dir < 0 ? ProfileAction::Previous : ProfileAction::Next);
        if (!action_pressed(key, context)) {
            continue;
        }
        if (!ctx.profiles.active()) {
            ctx.overlay.set_message(Overlay::Message::Settings,
                                    "8/9: sin perfiles (rally.exe --perfiles <carpeta>)", kText,
                                    kShortMessageNs);
            continue;
        }
        const int count = static_cast<int>(ctx.profiles.set.profiles.size());
        apply_profile_index(ctx, next_profile_index(ctx.profiles.index, count, dir));
        return; // un solo cambio de perfil por fotograma
    }
}

RecordingTag DemoWorld::profile_tag(const DemoContext& ctx) const {
    RecordingTag tag;
    const Profile* profile = ctx.profiles.applied();
    if (profile == nullptr || ctx.mode.blind) {
        return tag;
    }
    const std::time_t now = std::time(nullptr);
    std::tm local{};
    localtime_s(&local, &now);
    char stamp[32];
    std::strftime(stamp, sizeof(stamp), "%Y-%m-%d %H:%M:%S", &local);
    tag.valid = true;
    tag.stamp = stamp;
    tag.profile_file = profile->file;
    tag.profile_name = profile->name;
    tag.modified = ctx.profiles.snapshot != take_snapshot(ctx.settings, ctx.mode, ctx.stage,
                                                          ctx.car_path, notes_.bot_enabled());
    return tag;
}

void DemoWorld::update_profile_indicator(DemoContext& ctx) {
    // El indicador fijo: el perfil aplicado, con «*» si el estado ya no es el suyo. Un solo sitio,
    // una vez por fotograma y fuera del paso; a ciegas no se ve.
    const Profile* profile = ctx.profiles.applied();
    if (profile == nullptr || ctx.mode.blind) {
        if (!profile_shown_.empty()) {
            ctx.overlay.clear_message(Overlay::Message::Profile);
            profile_shown_.clear();
        }
        return;
    }
    ctx.profiles.modified =
        ctx.profiles.snapshot !=
        take_snapshot(ctx.settings, ctx.mode, ctx.stage, ctx.car_path, notes_.bot_enabled());
    std::string label = profile_label(ctx.profiles.applied_index,
                                      static_cast<int>(ctx.profiles.set.profiles.size()), *profile,
                                      ctx.profiles.modified, ctx.mode.hide_config);
    if (label != profile_shown_) {
        ctx.overlay.set_message(Overlay::Message::Profile, label, kStrong);
        profile_shown_ = std::move(label);
    }
}

void DemoWorld::show_tablet_order(DemoContext& ctx, const TabletApplied& applied) {
    if (!applied.valid) {
        ctx.overlay.set_message(Overlay::Message::Action,
                                "copiloto: sin acciones (data/game/actions.txt)", kError,
                                kShortMessageNs);
        return;
    }
    const game::ActionDef& def = actions_.table().actions[applied.action];
    if (!applied.result.ok()) {
        ctx.overlay.set_message(Overlay::Message::Action,
                                "copiloto: " + def.name + ": " +
                                    reject_text(applied.result.reject, &def),
                                kError, kShortMessageNs);
    } else if (applied.kind == game::EventKind::Request) {
        ctx.overlay.set_message(Overlay::Message::Action,
                                "copiloto: " + def.name + ", " +
                                    duration_text(applied.result.end - applied.result.start),
                                kText, kShortMessageNs);
    }
    // Una cancelación aceptada se dice con la transición (after_steps).
}

void DemoWorld::start_host(DemoContext& ctx, bool open) {
    host_ = std::make_unique<net::Host>();
    std::string error;
    if (!host_->start(net::kDefaultPort, error, open)) {
        // Otra instancia ya hace de host: el juego sigue igual, sin copiloto.
        host_.reset();
        ctx.overlay.set_message(Overlay::Message::Network,
                                "red: puerto " + std::to_string(net::kDefaultPort) +
                                    " ocupado; sin copiloto",
                                kError, kSettingsMessageNs);
        return;
    }
    ctx.network.host = true;
    ctx.network.port = host_->port();
    // Lo que escucha de verdad, no lo que se pidió.
    ctx.network.open = host_->listen_address() == net::kAnyAddress;
    if (ctx.network.open) {
        ctx.overlay.set_message(Overlay::Message::Network,
                                "red: puerto " + std::to_string(ctx.network.port) +
                                    ", escuchando en todas las interfaces",
                                kStrong, kSettingsMessageNs);
    }
    publish_world(ctx);
}

void DemoWorld::publish_world(DemoContext& ctx) {
    // A ciegas no se manda nada: la ventana del copiloto enseñaría la superficie. El copiloto se
    // queda con el último mundo; al salir del modo, el mundo nuevo se publica aquí.
    if (host_ && !ctx.mode.blind) {
        host_->set_world(io::serialize_world(ctx.desc), car_text_, ctx.world->zone_hash(),
                         ctx.world->stage_ground_hash());
    }
}

void DemoWorld::update_network(DemoContext& ctx) {
    NetworkInfo& info = ctx.network;
    const std::int64_t begin = now_ns();
    host_->service();
    // Las órdenes de notas del copiloto: se aplican a la cola, se registran y se publica su estado.
    // Fuera del paso de simulación; solo se lee la `s` del coche.
    {
        const sim::StageRunState* run = ctx.world->stage_run();
        notes_.pump(*host_, static_cast<std::uint64_t>(ctx.world->telemetry().step),
                    run != nullptr ? run->s : 0.0);
        // La tablet del copiloto: sus órdenes, una tras otra, como Copilot de la máquina de
        // acciones; no se reinicia con el mundo (el contador solo sube).
        const TabletApplied tablet = apply_tablet_orders(
            *host_, actions_, ctx.golden == nullptr ? recording_.recorder() : nullptr, tablet_);
        if (tablet.count > 0) {
            show_tablet_order(ctx, tablet);
        }
        const std::string error = notes_.take_error();
        if (!error.empty()) {
            ctx.overlay.set_message(Overlay::Message::Network, error, kError, kSettingsMessageNs);
        }
    }
    const std::int64_t serviced = now_ns();
    const bool connected = host_->copilot_connected();
    if (connected != copilot_connected_) {
        copilot_connected_ = connected;
        ctx.overlay.set_message(Overlay::Message::Network,
                                connected ? "red: copiloto conectado"
                                          : "red: copiloto desconectado",
                                kText, kShortMessageNs);
    }
    // Un paso nuevo se manda solo si el mundo se ha publicado: la telemetría ya cuenta los pasos
    // desde el build y el botón de recolocar se ha visto en alguno de ellos desde el último envío.
    if (!ctx.mode.blind) {
        const bool reset = ctx.reset_presses != reset_presses_seen_;
        reset_presses_seen_ = ctx.reset_presses;
        host_->after_steps(*ctx.world, static_cast<std::uint32_t>(ctx.world->telemetry().step),
                           reset);
    }
    const std::int64_t end = now_ns();
    info.copilot = connected;
    info.copilot_local = connected && host_->copilot_local();
    info.blind_hold = connected && ctx.mode.blind;
    if (connected) {
        const net::LinkStats stats = host_->stats();
        info.rtt_ms = stats.rtt_s * 1000.0;
        info.rtt_variance_ms = stats.rtt_variance_s * 1000.0;
        info.sent = stats.sent;
        info.cpu.add(end, end - begin);
        info.service_cpu.add(end, serviced - begin);
        if (end - net_published_ns_ >= PerfStats::kPeriodNs) {
            info.cpu.publish(end);
            info.service_cpu.publish(end);
            net_published_ns_ = end;
        }
    }
}

void DemoWorld::update_bot_message(DemoContext& ctx) {
    // Fijo mientras el bot esté encendido en un mundo de tramo; se cambia solo al cambiar el
    // estado.
    BotShown now = BotShown::Off;
    if (ctx.mode.stage && notes_.bot_present() && notes_.bot_enabled()) {
        now = notes_.copilot_present() ? BotShown::Waiting : BotShown::Active;
    }
    if (now == bot_shown_) {
        return;
    }
    bot_shown_ = now;
    if (now == BotShown::Off) {
        ctx.overlay.clear_message(Overlay::Message::Bot);
    } else {
        ctx.overlay.set_message(Overlay::Message::Bot,
                                now == BotShown::Active
                                    ? "notas: bot activo (F lo apaga)"
                                    : "notas: bot en espera, hay un copiloto conectado",
                                now == BotShown::Active ? kStrong : kDim);
    }
}

void DemoWorld::after_steps(DemoContext& ctx, Gamepads& /*pads*/, float /*frame_impact*/,
                            std::int64_t /*frame_ns*/) {
    if (host_) {
        update_network(ctx);
    } else if (ctx.golden == nullptr && ctx.world->stage_run() != nullptr) {
        // Sin red (puerto ocupado): el bot funciona igual; la cola y el panel son locales.
        notes_.flush_bot(static_cast<std::uint64_t>(ctx.world->telemetry().step),
                         ctx.world->stage_run()->s);
    }
    update_bot_message(ctx);
    // Tramo: los sucesos de la pasada desde el fotograma anterior (contadores, no estados).
    if (ctx.mode.stage && ctx.golden == nullptr && ctx.world->stage_run() != nullptr) {
        const StageMessages messages = stage_events_.observe(*ctx.world->stage_run());
        if (!messages.events.empty()) {
            ctx.overlay.set_message(Overlay::Message::Stage, messages.events, kStrong,
                                    kShortMessageNs);
        }
        if (!messages.finish.empty()) {
            ctx.overlay.set_message(Overlay::Message::StageFinish, messages.finish, kStrong,
                                    kStageFinishMessageNs);
        }
    }
    // Los cambios de la máquina que se dicen en pantalla (cancelaciones y efecto sobre la
    // tablet), fuera del paso.
    std::array<game::Transition, 8> pending;
    for (std::size_t n = actions_.drain(pending); n > 0; n = actions_.drain(pending)) {
        for (std::size_t i = 0; i < n; ++i) {
            std::string text = transition_text(pending[i], actions_.table());
            if (!text.empty()) {
                const bool cancelled = pending[i].kind == game::TransitionKind::Cancelled;
                ctx.overlay.set_message(Overlay::Message::Action, std::move(text),
                                        cancelled ? kError : kText, kShortMessageNs);
            }
        }
    }
}

void DemoWorld::reload_car(DemoContext& ctx) {
    if (load_car(ctx, ctx.car_path, "F5")) {
        ctx.overlay.set_message(Overlay::Message::Car,
                                ctx.mode.config_hidden()
                                    ? std::string("F5: coche recargado")
                                    : "F5: coche recargado de " + file_name(ctx.car_path) + " (" +
                                          std::to_string(static_cast<int>(ctx.car.mass)) + " kg)",
                                kText, kShortMessageNs);
    }
}

void DemoWorld::next_car(DemoContext& ctx) {
    const std::filesystem::path current = utf8_path(ctx.car_path);
    const std::u8string current_name = current.filename().u8string();
    std::size_t next = 0;
    for (std::size_t i = 0; i < kCarConfigs.size(); ++i) {
        if (std::string(current_name.begin(), current_name.end()) == kCarConfigs[i]) {
            next = (i + 1) % kCarConfigs.size();
        }
    }
    const std::u8string path =
        (current.parent_path() / std::filesystem::path(kCarConfigs[next])).u8string();
    if (load_car(ctx, std::string(path.begin(), path.end()), "F8")) {
        ctx.overlay.set_message(Overlay::Message::Car,
                                ctx.mode.config_hidden()
                                    ? std::string("F8: configuración siguiente")
                                    : "F8: configuración " + file_name(ctx.car_path),
                                kText, kShortMessageNs);
    }
}

bool DemoWorld::load_car(DemoContext& ctx, const std::string& path, const char* key) {
    std::string text;
    std::string error;
    if (!io::read_file(path, text, error)) {
        ctx.overlay.set_message(Overlay::Message::Car,
                                std::string(key) + ": no se puede leer " + path + ": " + error,
                                kError);
        return false;
    }
    const sim::CarParseResult parsed = sim::parse_car(text, sim::CarKeys::Full);
    if (!parsed.ok) {
        ctx.overlay.set_message(Overlay::Message::Car,
                                std::string(key) + ": " + file_name(path) + ", " + parsed.error +
                                    " (sigue el coche anterior)",
                                kError);
        return false;
    }
    // El coche nuevo sale parado donde lo dejaría recolocar (en el recinto, en su salida).
    const Vec3d at = ctx.poses.current_car.position;
    ctx.car_path = path;
    car_text_ = std::move(text);
    ctx.car = parsed.car;
    describe(ctx);
    if (const sim::TestZone* zone = ctx.world->zone(); zone != nullptr && !ctx.zone_bench) {
        const sim::RespawnPoint& r =
            zone->respawns()[static_cast<std::size_t>(zone->respawn_for(at.x, at.z))];
        ctx.desc.car_spawn.x = r.x;
        ctx.desc.car_spawn.y = zone->ground_height(r.x, r.z);
        ctx.desc.car_spawn.z = r.z;
        ctx.desc.car_spawn.yaw = static_cast<float>(r.yaw);
    }
    // Con la descripción ya hecha (la salida en el punto de recolocación): solo mundo nuevo.
    ctx.rebuild = std::max(ctx.rebuild, Rebuild::Reset);
    return true;
}

void DemoWorld::begin_frame(DemoContext& ctx, const DemoFrame& frame) {
    // En pausa se dibuja siempre el mismo estado: todos los fotogramas son idénticos.
    ctx.blend = ctx.interpolate && !ctx.paused;
    update_profile_indicator(ctx);
    ScenePoses& p = ctx.poses;
    p.drawn.resize(p.current.size());
    for (std::size_t i = 0; i < p.current.size(); ++i) {
        p.drawn[i] =
            ctx.blend ? interpolate(p.previous[i], p.current[i], frame.steps.alpha) : p.current[i];
    }
    p.drawn_car =
        ctx.blend ? interpolate(p.previous_car, p.current_car, frame.steps.alpha) : p.current_car;
    p.drawn_wheels = p.current_wheels;
    if (ctx.blend) {
        for (std::size_t i = 0; i < p.drawn_wheels.size(); ++i) {
            p.drawn_wheels[i] =
                interpolate_wheel(p.previous_wheels[i], p.current_wheels[i], frame.steps.alpha);
        }
    }
    if (!recording_.error().empty()) {
        ctx.overlay.set_message(Overlay::Message::Recording,
                                "grabación: ERROR: " + recording_.error(), kError);
    }
}

void DemoWorld::draw_3d(DemoContext& ctx, const DemoFrame& /*frame*/) {
    const Vec3d& origin = ctx.frame_camera.origin;
    const ScenePoses& p = ctx.poses;
    if (ctx.mode.stage) {
        // «Todo el tramo» ve los 1420 m: la distancia de dibujo es la de esa cámara.
        stage_scene_.draw(ctx.frame_camera.eye, origin,
                          ctx.view == 2 && ctx.stage_overview ? ctx.stage_overview->draw_distance
                                                              : kStageDrawDistance);
        draw_car(p.drawn_car, ctx.car, p.drawn_wheels, origin);
    } else if (ctx.mode.zone) {
        if (ctx.stage_draw != nullptr) {
            ctx.stage_draw->draw(ctx.frame_camera.eye, origin);
        } else {
            zone_draw_.draw(ctx.frame_camera.eye, origin);
        }
        for (std::size_t i = 0; i < p.drawn.size(); ++i) {
            draw_box(p.drawn[i], ctx.desc.bodies[i], body_color(ctx.desc, i), origin);
        }
        draw_car(p.drawn_car, ctx.car, p.drawn_wheels, origin);
    } else {
        for (std::size_t i = 0; i < p.drawn.size(); ++i) {
            draw_box(p.drawn[i], ctx.desc.bodies[i], body_color(ctx.desc, i), origin);
            if (i == 0) {
                draw_floor_grid(ctx.desc.bodies[0], origin);
            }
        }
        draw_car(p.drawn_car, ctx.car, p.drawn_wheels, origin);
        draw_posts(ctx.desc.bodies[0], origin);
        // El bosque (demo_measure) va después, alrededor del recinto.
    }
}

} // namespace rally::platform
