#include "platform/demo_screen.h"

#include "platform/action_driver.h"
#include "platform/audio_output.h"
#include "platform/debug_lines.h"
#include "platform/debug_panel.h"
#include "platform/demo_common.h"
#include "platform/demo_profile_keys.h"
#include "platform/demo_screen_keys.h"
#include "platform/fixed_step_clock.h"
#include "platform/forest_layout.h"
#include "platform/frame_log.h"
#include "platform/frame_pacer.h"
#include "platform/gamepad.h"
#include "platform/input.h"
#include "platform/input_shaping.h"
#include "platform/keys_raylib.h"
#include "platform/mouse_steer.h"
#include "platform/net_debug_text.h"
#include "platform/perf_counter.h"
#include "platform/profile_banner.h"
#include "platform/recording_session.h"
#include "platform/screen_layout.h"
#include "platform/stage_hud.h"
#include "platform/stage_scene.h"
#include "platform/telemetry_graphs.h"
#include "platform/ui_text.h"
#include "platform/zone_draw.h"

#include <SDL3/SDL_video.h>
#include <raylib.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <string>

namespace rally::platform {

using namespace demo;

namespace {

// Barra de un eje en [-1, 1]: el valor aplicado relleno desde el centro y el objetivo como
// una marca blanca. Medidas del diseño de la pantalla (axis_bar_width).
void draw_axis_bar(int x, int y, int width, int height, float target, float applied) {
    const int center = x + width / 2;
    const auto offset = [width](float value) {
        return static_cast<int>(std::clamp(value, -1.0f, 1.0f) * static_cast<float>(width / 2));
    };
    DrawRectangle(x, y, width, height, Color{60, 64, 72, 255});
    const int fill = offset(applied);
    DrawRectangle(std::min(center, center + fill), y, std::abs(fill), height,
                  Color{230, 160, 60, 255});
    const int mark = std::max(1, height / 5);
    DrawRectangle(center + offset(target) - 1, y - mark, 3, height + 2 * mark, RAYWHITE);
    DrawRectangle(center, y, 1, height, Color{150, 156, 168, 255});
}

// Tiempo en pasos como segundos, o "--" si no hay.
struct LapText {
    char text[24];
};
LapText lap_text(std::int64_t steps) {
    LapText out{};
    if (steps < 0) {
        std::snprintf(out.text, sizeof(out.text), "--");
    } else {
        std::snprintf(out.text, sizeof(out.text), "%.2f s",
                      static_cast<double>(steps) / kStepsPerSecond);
    }
    return out;
}

} // namespace

DemoScreen::DemoScreen(const DemoContext& ctx) {
    if (ctx.golden != nullptr) {
        help_page_ = ctx.golden->help_page;
        if (ctx.golden->debug) {
            debug_.show_first();
        }
        for (int i = 0; i < ctx.golden->graphs; ++i) {
            graphs_.press(ctx.mode.blind, default_graph_pages());
        }
    }
}

void DemoScreen::handle_keys(DemoContext& ctx, FramePacer& /*pacer*/, PerfCounter& perf) {
    const std::uint8_t context = ctx.frame_key_context;
    if (action_pressed(action(ScreenAction::Help), context)) {
        // Páginas: 1 → 2 → … → oculta (desde la 2.7 la ayuda no cabe en una).
        const int pages = ctx.overlay.layout().help.pages;
        help_page_ = help_page_ + 1 < pages ? help_page_ + 1 : -1;
    }
    if (action_pressed(action(ScreenAction::DebugPanel), context)) {
        debug_.press();
    }
    if (action_pressed(action(ScreenAction::Graphs), context)) {
        graphs_.press(ctx.mode.blind, default_graph_pages());
    }
    if (action_pressed(action(ScreenAction::Perf), context)) {
        perf.set_visible(!perf.visible());
    }
}

void DemoScreen::on_world_rebuilt(DemoContext& /*ctx*/) { telemetry_history_.clear(); }

void DemoScreen::after_step(DemoContext& ctx) { telemetry_history_.push(ctx.world->telemetry()); }

void DemoScreen::draw_2d(DemoContext& ctx, const DemoFrame& frame) {
    // Texto en pantalla: cada capa en su sitio (platform/screen_layout).
    draw_indicator(ctx, frame);
    const UiRect& hint = ctx.overlay.rect(Layer::HelpHint);
    ctx.overlay.text(Layer::HelpHint, hint.x, hint.y, layer_samples(Layer::HelpHint)[0], kDim);
    // La ayuda ocupa el sitio de los paneles de arriba: mientras se ve, no se dibujan
    // (screen_layout, layers_exclusive). Siguen encendidos y vuelven al cerrarla.
    if (help_page_ >= 0) {
        // Los nombres de los botones, los de la familia del mando activo (con --golden, los de
        // Xbox).
        const char* type = ctx.golden != nullptr ? nullptr : frame.driver.gamepads().active_type();
        draw_help(ctx, pad_family_from_type(type), type);
    } else {
        if (debug_.visible()) {
            draw_debug(ctx, frame);
        }
        if (graphs_.visible(ctx.mode.blind) >= 0) {
            draw_telemetry_graphs(telemetry_history_, graphs_.visible(ctx.mode.blind), ctx.overlay);
        }
        if (ctx.audio != nullptr) {
            frame.perf.set_audio(ctx.audio->stats());
        }
        frame.perf.set_network(ctx.network.copilot ? &ctx.network.cpu : nullptr);
        const int render_width = ctx.target.id != 0 ? ctx.target.texture.width : GetScreenWidth();
        const int render_height =
            ctx.target.id != 0 ? ctx.target.texture.height : GetScreenHeight();
        frame.perf.draw(frame.pacer, frame.clock, ctx.snap, render_width, render_height,
                        ctx.overlay);
    }
    // El anillo, siempre y el último: encima de la ayuda si está abierta.
    draw_action_ring(ctx, frame);
    draw_profile_banner(ctx);
}

void DemoScreen::draw_profile_banner(DemoContext& ctx) {
    // Al cambiar de perfil de prueba, unos segundos en grande: el nombre y qué mirar, partido por
    // palabras (nunca cortado). A ciegas no se ve (el nombre dice la superficie y el coche); con
    // --hide-config, solo el número.
    ProfileRun& run = ctx.profiles;
    if (!run.active() || ctx.mode.blind || ctx.golden != nullptr ||
        now_ns() >= run.banner_until_ns) {
        return;
    }
    const Profile& profile = run.selected();
    const int count = static_cast<int>(run.set.profiles.size());
    ctx.overlay.panel(Layer::Profile, kPanelBackground);
    const UiMetrics& m = ctx.overlay.metrics();
    const UiRect& r = ctx.overlay.rect(Layer::Profile);
    const int x = ctx.overlay.content_x(Layer::Profile);
    int y = ctx.overlay.content_y(Layer::Profile);
    const int width = r.w - 2 * m.padding;
    const std::string title =
        profile_label(run.index, count, profile, false, ctx.mode.config_hidden());
    ctx.overlay.text(Layer::Profile, x, y, title, kStrong, true);
    y += m.big_line;
    if (ctx.mode.config_hidden()) {
        return;
    }
    for (const std::string& line :
         wrap_text(profile.look, m.big_font, width, kProfileBannerLines - 1)) {
        ctx.overlay.text(Layer::Profile, x, y, line, kText, true);
        y += m.big_line;
    }
}

void DemoScreen::draw_action_ring(DemoContext& ctx, const DemoFrame& frame) {
    // Anillo de progreso de lo que se está haciendo con una pausa: recolocar mantenido 0,4 s (lote
    // 8) o la acción en curso del copiloto (tarea 2.9). Se dibuja siempre, también con la ayuda
    // abierta: encima de ella y con un fondo propio (screen_layout, layers_overdraw). Decisión
    // provisional del carril: si coinciden, recolocar ocupa la capa (el jugador lo está haciendo a
    // propósito, 0,4 s como mucho) y el de la acción vuelve al soltar; al disparar se oculta.
    if (frame.driver.reset_hold().active()) {
        draw_ring(ctx, frame.driver.reset_hold().fraction(), "recolocar");
        return;
    }
    if (ctx.actions == nullptr) {
        return;
    }
    const RingState ring = ring_state(ctx.actions->copilot_progress());
    if (!ring.visible) {
        return;
    }
    // La acción · la fase: lo llena la duración de la acción (en pasos) hasta que haya
    // animaciones.
    const std::string& name = ctx.actions->table().actions[ring.action].name;
    draw_ring(ctx, ring.fraction, name + " · " + std::string(phase_name(ring.phase)));
}

void DemoScreen::draw_ring(DemoContext& ctx, float fraction, const std::string& label) {
    const UiRect& r = ctx.overlay.rect(Layer::ActionRing);
    if (help_page_ >= 0) {
        ctx.overlay.panel(Layer::ActionRing, kPanelBackground);
    }
    const RingGeometry& g = ctx.overlay.layout().ring;
    const float outer = 0.5f * static_cast<float>(g.diameter);
    const float inner = outer - static_cast<float>(g.thickness);
    const Vector2 center{static_cast<float>(r.x) + 0.5f * static_cast<float>(r.w),
                         static_cast<float>(r.y) + outer};
    DrawRing(center, inner, outer, 0.0f, 360.0f, 48, Color{60, 64, 72, 215});
    DrawRing(center, inner, outer, -90.0f, -90.0f + 360.0f * fraction, 48, kStrong);
    // El texto, centrado bajo el anillo (recortado si es largo).
    const int width = text_width(label, ctx.overlay.metrics().font);
    const int x = width <= r.w ? r.x + (r.w - width) / 2 : r.x;
    ctx.overlay.text_fit(Layer::ActionRing, x, r.y + g.label_y, label, kText);
}

void DemoScreen::draw_indicator(DemoContext& ctx, const DemoFrame& frame) {
    const DriverInput& driver = frame.driver;
    // Velocidad horizontal, marcha (con la del cambio en curso), rpm, presión del turbo y modo
    // de la caja tras el último paso (indicadores provisionales: el salpicadero llega en la 2.7);
    // la configuración, salvo a ciegas o con --hide-config; en la zona, la vuelta en curso y la
    // mejor (contadas en pasos por la simulación); a ciegas, la prueba.
    const sim::BodyVelocity v = ctx.world->car_velocity();
    const double speed = std::sqrt(static_cast<double>(v.vx * v.vx + v.vz * v.vz));
    const sim::DrivetrainOutput& drive = ctx.world->car_controller().drivetrain();
    const char* gear_names[] = {"R", "N", "1", "2", "3", "4", "5"};
    char gear_text[16];
    if (drive.shifting) {
        std::snprintf(gear_text, sizeof(gear_text), "%s>%s", gear_names[drive.gear + 1],
                      gear_names[drive.target_gear + 1]);
    } else {
        std::snprintf(gear_text, sizeof(gear_text), "%s", gear_names[drive.gear + 1]);
    }
    std::string car_name;
    // En el tramo el indicador no dice el coche: no cabría con el reloj (F8 lo dice al cambiarlo).
    if (!ctx.mode.config_hidden() && !ctx.mode.stage) {
        const std::u8string name = utf8_path(ctx.car_path).stem().u8string();
        car_name.assign(name.begin(), name.end());
    }
    const std::string base =
        hud_base_text(speed, gear_text, ctx.settings.sequential,
                      static_cast<double>(drive.engine_omega) * 30.0 / 3.14159265358979323846,
                      static_cast<double>(drive.boost), car_name);
    char text[240];
    int used = std::snprintf(text, sizeof(text), "%s", base.c_str());
    if (ctx.mode.stage && ctx.world->stage_run() != nullptr) {
        // Tramo: el reloj de la pasada (pasos de la simulación) y, tras la meta, sus cuentas.
        used += std::snprintf(text + used, sizeof(text) - static_cast<std::size_t>(used), "   %s",
                              (stage_indicator_text(ctx.stage.name, *ctx.world->stage_run()) +
                               irregularity_suffix(ctx.stage))
                                  .c_str());
    }
    if (ctx.mode.zone) {
        const sim::LapState& lap = *ctx.world->lap();
        used += std::snprintf(text + used, sizeof(text) - static_cast<std::size_t>(used),
                              "   vuelta %s   mejor %s", lap_text(lap.current()).text,
                              lap_text(lap.best_lap).text);
        // Carretera: la pasada en curso o, si no hay, la última, con sus recolocaciones.
        const sim::RoadRunState& run = *ctx.world->road_run();
        const bool running = run.run_start >= 0;
        if (running || run.last_run >= 0) {
            const std::int32_t resets = running ? run.resets : run.last_resets;
            used += std::snprintf(text + used, sizeof(text) - static_cast<std::size_t>(used),
                                  "   carretera %s%s", running ? "" : "última ",
                                  lap_text(running ? run.current() : run.last_run).text);
            if (resets > 0) {
                used += std::snprintf(text + used, sizeof(text) - static_cast<std::size_t>(used),
                                      " · %d recol.", resets);
            }
        }
    }
    if (ctx.mode.blind) {
        used += std::snprintf(text + used, sizeof(text) - static_cast<std::size_t>(used),
                              "   A CIEGAS · Prueba %d/%d", ctx.mode.blind_trial + 1,
                              sim::kBlindTrials);
    }
    if (driver.mouse_enabled()) {
        // Volante del ratón: la O es su posición, de tope a tope; en el centro, +. Sin capturar
        // (pausa o foco perdido), el volante está en el centro.
        std::snprintf(text + used, sizeof(text) - static_cast<std::size_t>(used),
                      "   volante [%s]%s", wheel_bar(driver.mouse().steer()).data(),
                      driver.mouse_captured() ? "" : " suelto");
    }
    const UiRect& r = ctx.overlay.rect(Layer::Indicator);
    ctx.overlay.text(Layer::Indicator, r.x, r.y, text, kStrong, true);
}

void DemoScreen::draw_help(DemoContext& ctx, PadFamily family, const char* type) {
    // Encabezados de bloque en el color de los títulos; las teclas que no valen en el contexto
    // actual, en gris.
    const ScreenLayout& layout = ctx.overlay.layout();
    const HelpGrid& grid = layout.help;
    const std::span<const KeyBinding> table = help_table(ScreenKind::Game);
    const std::uint8_t context = ctx.key_context();
    ctx.overlay.panel(Layer::Help, kPanelBackground);
    const int x0 = ctx.overlay.content_x(Layer::Help);
    const int y0 = ctx.overlay.content_y(Layer::Help);
    // Si la ventana cambia de tamaño, puede haber menos páginas.
    const int page = std::min(help_page_, grid.pages - 1);
    ctx.overlay.text(Layer::Help, x0, y0, help_title(page, grid.pages), kDim);
    for (const HelpCell& cell : grid.cells) {
        if (cell.page != page) {
            continue;
        }
        const int x = x0 + cell.column * (grid.column_width + grid.column_gap);
        const int y = y0 + cell.row * layout.m.line;
        if (cell.binding < 0) {
            ctx.overlay.text(Layer::Help, x, y, key_block_name(cell.block), kTitle);
            continue;
        }
        const KeyBinding& b = table[static_cast<std::size_t>(cell.binding)];
        // Las teclas de perfil (8 / 9) valen solo con --perfiles: sin ellos, en gris.
        const bool applies =
            (b.contexts & context) != 0 && (b.table != &kProfileKeys || ctx.profiles.active());
        const Color color = applies ? kText : kUnavailable;
        ctx.overlay.text(Layer::Help, x, y, binding_label_short(b, family, type), color);
        ctx.overlay.text(Layer::Help, x + grid.text_x, y, b.text, color);
    }
}

void DemoScreen::draw_debug(DemoContext& ctx, const DemoFrame& frame) {
    const FrameSteps& steps = frame.steps;
    const FramePacer& pacer = frame.pacer;
    const DriverInput& driver = frame.driver;
    const sim::SimInput& input = frame.input;
    const float frame_impact = frame.frame_impact;
    const Vec3d& eye = ctx.frame_camera.eye;
    // Las líneas se reúnen por bloques (red, mando, entradas, grabación, coche, zona, cámara y
    // ritmo) y el panel se ajusta a lo que se dibuja de verdad (platform/debug_panel).
    const UiMetrics& m = ctx.overlay.metrics();
    DebugText text;
    const auto line = [&text](const std::string& s, Color color = kText) { text.add(s, color); };
    const auto line_fit = line;

    if (ctx.network.copilot || (ctx.network.host && ctx.network.open)) {
        // Con un copiloto conectado o con --abierto (la línea de escucha sale también sin
        // copiloto: es la única forma de ver que el argumento se leyó); si no, el panel es el de
        // siempre.
        text.block();
        if (ctx.network.host && ctx.network.open) {
            line_fit(host_listen_line(ctx.network.port));
        }
    }
    if (ctx.network.copilot) {
        if (ctx.network.blind_hold) {
            line_fit("red: a ciegas, no se envía al copiloto");
        } else {
            line_fit(host_link_line(ctx.network.copilot_local, ctx.network.sent));
            line_fit(host_rtt_line(ctx.network.rtt_ms, ctx.network.rtt_variance_ms));
        }
        if (!ctx.network.blind_hold) {
            line(TextFormat("red: CPU por fotograma %.3f ms (servicio %.3f ms)",
                            ctx.network.cpu.average() * 1e-6,
                            ctx.network.service_cpu.average() * 1e-6));
        }
    }
    text.block();
    const Gamepads& pads = driver.gamepads();
    if (ctx.golden != nullptr) {
        line("mando: (fijo en --golden)");
        line("gatillos: (fijo en --golden)");
    } else if (pads.active_name() != nullptr) {
        // Con dos papeles o con --mando, el número del mando en el orden (platform/pad_roles).
        line_fit(pads.position() > 0
                     ? TextFormat("mando %d: %s (%s)", pads.position(), pads.active_name(),
                                  pads.active_type())
                     : TextFormat("mando: %s (%s)", pads.active_name(), pads.active_type()));
        line(TextFormat("gatillos: RT %s, LT %s   conectados: %d",
                        pads.active_throttle_digital() ? "digital" : "analógico",
                        pads.active_brake_digital() ? "digital" : "analógico", pads.connected()));
    } else {
        line(pads.shared() ? "mando: sin mando asignado" : "mando: ninguno activo");
        line(TextFormat("gatillos: -   conectados: %d", pads.connected()));
    }
    // Barras: dirección, acelerador y freno; blanco el objetivo y naranja el aplicado (se dibujan
    // después de repartir las líneas, en el sitio de esta fila).
    const sim::ControlState& controls = ctx.world->controls();
    constexpr float kAxisScale = 1.0f / sim::kAxisMax;
    text.add_bars();
    const auto mode = [&input](std::uint16_t bit) {
        return (input.buttons & bit) != 0 ? "digital" : "analógico";
    };
    line(TextFormat("barras: dirección %s, acelerador %s, freno %s", mode(sim::kButtonSteerDigital),
                    mode(sim::kButtonThrottleDigital), mode(sim::kButtonBrakeDigital)));
    text.block();
    line(TextFormat("freno de mano: %3.0f %%   subir %d, bajar %d, recolocar %d",
                    100.0f * controls.handbrake * kAxisScale, ctx.shift_up_presses,
                    ctx.shift_down_presses, ctx.reset_presses));
    line(TextFormat("impacto: %.2f m/s   último que vibró: %.2f m/s (umbral %.1f)", frame_impact,
                    ctx.last_rumble_impact, kImpactThreshold));
    text.block();
    line_fit(TextFormat("grabación: %s   pasos: %llu", ctx.recording->name().c_str(),
                        static_cast<unsigned long long>(ctx.recording->steps())));
    text.block();
    if (ctx.mode.config_hidden()) {
        line("coche: (oculto)");
    } else {
        line_fit(TextFormat("coche: %s (%d kg)", file_name(ctx.car_path).c_str(),
                            static_cast<int>(ctx.car.mass)));
    }
    {
        const sim::DrivetrainOutput& d = ctx.world->car_controller().drivetrain();
        line_fit(debug_motor_line(d));
        line_fit(debug_clutch_line(d));
        line_fit(debug_axles_line(d));
        line_fit(debug_lsd_line(d));
    }

    // Zona: a ciegas no se dice la superficie ni la configuración.
    text.block();
    if (ctx.mode.stage) {
        line_fit(stage_debug_line(*ctx.world->stage_run(), ctx.stage.length));
        line_fit(stage_debug_counts_line(*ctx.world->stage_run()));
        const StageDraw* stage_draw =
            ctx.stage_scene != nullptr ? ctx.stage_scene->stage_draw() : nullptr;
        if (ctx.golden != nullptr) {
            line("suelo (CPU): (fijo en --golden)");
        } else if (stage_draw != nullptr && stage_draw->built()) {
            line(TextFormat("suelo (CPU): %.2f ms   media %.2f ms   máx. %.2f ms",
                            stage_draw->last_cpu_ms(), stage_draw->mean_cpu_ms(),
                            stage_draw->max_cpu_ms()));
        } else {
            line("suelo (CPU): - (tramo sin dibujar)");
        }
    } else if (!ctx.mode.zone) {
        line("zona: recinto de la fase 1");
        line("vueltas: -");
        line("suelo (CPU): -");
    } else {
        const sim::TestZone& zone = *ctx.world->zone();
        if (ctx.mode.blind) {
            line("zona: a ciegas");
        } else {
            const Pose& car = ctx.poses.current_car;
            const int area = zone.area_at(car.position.x, car.position.z);
            const char* where =
                area < 0 ? "fondo" : zone.areas()[static_cast<std::size_t>(area)].name;
            line(TextFormat("zona: %s (%s)   pista ciega: %s   carretera: %s", where,
                            sim::surface_name(zone.surface_at(car.position.x, car.position.z)),
                            sim::surface_name(zone.blind_surface()),
                            sim::surface_name(zone.road_surface())));
        }
        const sim::LapState& lap = *ctx.world->lap();
        line(TextFormat("vueltas: %d   última: %s", lap.laps, lap_text(lap.last_lap).text));
        const sim::RoadRunState& run = *ctx.world->road_run();
        line(TextFormat("carretera: %d pasadas   última: %s (%d recol.)   mejor sin recolocar: %s",
                        run.runs, lap_text(run.last_run).text, run.last_resets,
                        lap_text(run.best_clean).text));
        if (ctx.golden != nullptr) {
            line("suelo (CPU): (fijo en --golden)");
        } else {
            line(TextFormat("suelo (CPU): %.2f ms   media %.2f ms   máx. %.2f ms",
                            ctx.zone_draw->last_cpu_ms(), ctx.zone_draw->mean_cpu_ms(),
                            ctx.zone_draw->max_cpu_ms()));
        }
    }

    text.block();
    const char* view_name = ctx.zone_bench   ? "medida del suelo"
                            : ctx.view == 0  ? "ojo del conductor"
                            : ctx.view == 1  ? "persecución"
                            : ctx.mode.stage ? (ctx.view == 2 ? "todo el tramo" : "fija")
                            : !ctx.mode.zone ? "fija"
                                             : "toda la zona";
    const std::string stage_world = "tramo " + short_stage_name(ctx.stage.name);
    line(TextFormat("cámara: %s   mundo: %s", view_name,
                    ctx.mode.stage             ? stage_world.c_str()
                    : ctx.mode.zone            ? "zona de pruebas"
                    : ctx.mode.far_from_origin ? "recinto a 20 km del origen"
                                               : "recinto en el origen"));
    line(ctx.world_float ? "render: FLOAT DEL MUNDO (depuración)" : "render: relativo a la cámara");
    line(ctx.forest_mode == ForestMode::Off
             ? TextFormat("bosque: %s", forest_mode_name(ctx.forest_mode))
             : TextFormat("bosque: %s, %d árboles de %d triáng.", forest_mode_name(ctx.forest_mode),
                          kForestTrees, kTreeTriangles));
    line(TextFormat("ojo: %.3f, %.3f, %.3f m", eye.x, eye.y, eye.z));
    line(TextFormat("asiento: alto %d cm, adelante %d cm, derecha %d cm", ctx.settings.seat.up,
                    ctx.settings.seat.forward, ctx.settings.seat.right));
    line(aids_summary(ctx.settings).c_str());

    text.block();
    const char* target =
        pacer.target() == FrameTarget::MonitorRate ? "frecuencia del monitor" : "30 fps";
    line(
        TextFormat("ritmo: %s   sincronización vertical: %s", target, pacer.vsync() ? "sí" : "no"));
    if (ctx.golden != nullptr) {
        line("monitor: (fijo en --golden)");
        line("temporizador: (fijo en --golden)");
    } else {
        int actual_interval = 0;
        const bool interval_known = SDL_GL_GetSwapInterval(&actual_interval);
        line(TextFormat("monitor: %.2f Hz   intervalo pedido %d, real (SDL) %s",
                        pacer.refresh_rate(), pacer.swap_interval(),
                        interval_known ? TextFormat("%d", actual_interval) : "desconocido"));
        line(!pacer.uses_timer()             ? "temporizador: no"
             : pacer.high_resolution_timer() ? "temporizador: de alta resolución"
                                             : "temporizador: de 1 ms");
    }
    line(TextFormat("interpolación: %s   pantalla: %s", ctx.interpolate ? "sí" : "no",
                    IsWindowState(FLAG_BORDERLESS_WINDOWED_MODE) ? "completa sin bordes"
                                                                 : "ventana"));
    line(TextFormat("registro: %s", ctx.frame_log->active() ? ctx.frame_log->name() : "no"));
    line(TextFormat("pasos en el fotograma: %d   alpha: %.2f", steps.count, steps.alpha));
    const DebugDrawn drawn = debug_.draw(ctx.overlay, text, GetTime());
    if (drawn.bars_y >= 0) {
        const int bar_width = axis_bar_width(m);
        const int bar_height = m.font * 4 / 5;
        const int x = drawn.bars_x;
        const int bar_y = drawn.bars_y + (m.line - bar_height) / 2;
        draw_axis_bar(x, bar_y, bar_width, bar_height, input.steer * kAxisScale,
                      controls.steer.applied * kAxisScale);
        draw_axis_bar(x + bar_width + m.font, bar_y, bar_width, bar_height,
                      input.throttle * kAxisScale, controls.throttle.applied * kAxisScale);
        draw_axis_bar(x + 2 * (bar_width + m.font), bar_y, bar_width, bar_height,
                      input.brake * kAxisScale, controls.brake.applied * kAxisScale);
    }
}

} // namespace rally::platform
