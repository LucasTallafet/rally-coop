#include "io/crash_save.h"
#include "platform/copilot_app.h"
#include "platform/copilot_args.h"
#include "platform/drive_demo.h"
#include "platform/fatal_error.h"
#include "platform/fixed_step_clock.h"
#include "platform/forest_bench.h"
#include "platform/frame_pacer.h"
#include "platform/input.h"
#include "platform/input_shaping.h"
#include "platform/keys.h"
#include "platform/pad_roles.h"
#include "platform/perf_counter.h"
#include "platform/utf8_args.h"
#include "platform/window.h"
#include "sim/check.h"
#include "sim/jolt_runtime.h"

#include <raylib.h>

#include <algorithm>
#include <charconv>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <optional>
#include <string>
#include <system_error>
#include <vector>

// Piden la gráfica dedicada en PCs con dos gráficas (AMD PowerXpress y NVIDIA Optimus).
// Sin ellas, OpenGL puede elegir la integrada aunque el monitor esté en la dedicada.
// Los controladores solo buscan estos símbolos entre las exportaciones del .exe: en una
// biblioteca estática el enlazador los descartaría al no usarse, y en una DLL no se miran.
// El tipo es DWORD (unsigned long) sin incluir <windows.h>.
extern "C" {
__declspec(dllexport) unsigned long AmdPowerXpressRequestHighPerformance = 1;
__declspec(dllexport) unsigned long NvOptimusEnablement = 1;
}

int main(int argc, char** argv) {
    if (!rally::sim::jolt_abi_matches()) {
        rally::platform::show_fatal_error(
            "Jolt se compiló con definiciones distintas a las del juego.");
        return 1;
    }
    // Si salta un RALLY_CHECK, primero se guarda la grabación en curso (incompleta) y después
    // se muestra el error.
    rally::sim::set_check_handler([](const char* message) {
        rally::io::save_crash_recording();
        rally::platform::show_fatal_error(message);
    });

    const rally::sim::JoltRuntime jolt;
    // --copiloto [dirección[:puerto]]: la segunda instancia (ventana del copiloto), otra ventana y
    // otro bucle. Errores por stderr y código 2, como --golden.
    rally::platform::CopilotArgs copilot;
    std::string copilot_error;
    if (!rally::platform::parse_copilot_args(argc, argv, copilot, copilot_error)) {
        std::fprintf(stderr, "argumentos del copiloto: %s\n", copilot_error.c_str());
        return 2;
    }
    if (copilot.enabled) {
        return rally::platform::run_copilot(copilot);
    }
    rally::platform::Window window(1280, 720, "Rally Coop");
    rally::platform::FramePacer pacer;
    rally::platform::FixedStepClock clock;
    rally::platform::PerfCounter perf;
    // --golden: un fotograma de referencia de una grabación y fuera (tools/ci/golden.ps1).
    // Errores por stderr y código 2: sin ventana de error que pare la comprobación.
    bool golden_ok = true;
    if (const std::optional<rally::platform::GoldenFrame> golden =
            rally::platform::parse_golden_args(argc, argv, golden_ok);
        golden || !golden_ok) {
        std::string error = "uso: --golden <grabación> <paso> <salida.png> [--view "
                            "eye|chase|fixed] [--help-page N] [--debug] [--graphs N]";
        rally::io::Recording recording;
        if (golden_ok &&
            rally::platform::read_golden_recording(golden->recording, recording, error)) {
            rally::platform::DriveDemo demo(*golden, recording);
            const rally::platform::DriverInput driver;
            if (demo.draw_golden(pacer, clock, driver, perf, error)) {
                return 0;
            }
        }
        std::fprintf(stderr, "--golden: %s\n", error.c_str());
        return 2;
    }
    // Los argumentos que son rutas, en UTF-8 (argv llega en la página de códigos ANSI).
    const std::vector<std::string> utf8_args = rally::platform::command_line_utf8();
    const auto arg = [&](int index) -> std::string {
        return utf8_args.size() == static_cast<std::size_t>(argc)
                   ? utf8_args[static_cast<std::size_t>(index)]
                   : std::string(argv[index]);
    };
    // --car <archivo> antes de crear la demo, resuelto como --tramo (tal cual si existe, y si no
    // desde la carpeta del exe hacia arriba); por defecto, el coche del repositorio.
    std::string car_path;
    std::string profiles_folder;
    for (int i = 1; i + 1 < argc; ++i) {
        if (std::strcmp(argv[i], "--car") == 0) {
            car_path = rally::platform::resolve_data_arg(arg(i + 1));
        } else if (std::strcmp(argv[i], "--perfiles") == 0) {
            profiles_folder = arg(i + 1);
        }
    }
    if (car_path.empty()) {
        car_path = rally::platform::default_car_path();
    }
    rally::platform::DriveDemo demo(car_path);
    TraceLog(LOG_INFO, "coche: %s", car_path.c_str());
    rally::platform::DriverInput driver;
    driver.gamepads().set_role(rally::platform::PadRole::Driver, copilot.pad);
    std::optional<rally::platform::ForestBench> bench;
    for (int i = 1; i < argc; ++i) {
        // Diagnóstico: registro de fotogramas, arranque en pantalla completa y medida del
        // bosque denso a 1920 × 1080 en pantalla completa sin bordes y sin sincronización
        // vertical, que deja a la GPU en un reloj bajo (se cierra al acabar).
        if (std::strcmp(argv[i], "--frame-log") == 0) {
            demo.start_frame_log();
        } else if (std::strcmp(argv[i], "--fullscreen") == 0) {
            window.toggle_fullscreen();
        } else if (std::strcmp(argv[i], "--bench-forest") == 0 && !bench) {
            // El bosque se mide alrededor del recinto de la fase 1.
            window.toggle_fullscreen();
            demo.use_arena();
            demo.set_render_size(1920, 1080);
            pacer.set_vsync(false);
            perf.set_visible(true);
            bench.emplace(demo);
        } else if (std::strcmp(argv[i], "--bench-zone") == 0 && !bench) {
            // Dibujo del suelo de la zona a la frecuencia del monitor, en pantalla completa sin
            // bordes (escribe rendimiento_zona_NNN.txt y se cierra).
            window.toggle_fullscreen();
            perf.set_visible(true);
            demo.start_zone_bench();
        } else if (std::strcmp(argv[i], "--bench-road") == 0 && !bench) {
            // Lo mismo por la carretera de prueba (rendimiento_carretera_NNN.txt).
            window.toggle_fullscreen();
            perf.set_visible(true);
            demo.start_zone_bench(true);
        } else if (std::strcmp(argv[i], "--bench-stage") == 0 && !bench) {
            // El tramo lazadas dibujado con la geometría de la física, de la salida a la meta a
            // 60 km/h, y después la carretera de prueba como referencia
            // (rendimiento_tramo_NNN.txt).
            window.toggle_fullscreen();
            demo.set_render_size(1920, 1080);
            perf.set_visible(true);
            // Con --tramo <archivo> (en cualquier posición de la línea) mide ese tramo.
            for (int k = 1; k + 1 < argc; ++k) {
                if (std::strcmp(argv[k], "--tramo") == 0) {
                    demo.set_stage_bench_path(rally::platform::resolve_data_arg(arg(k + 1)));
                }
            }
            demo.start_stage_bench();
        } else if (std::strcmp(argv[i], "--stage-shot") == 0 && i + 6 < argc && !bench) {
            // Diagnóstico del dibujo del tramo (bordes-dibujo): --stage-shot <x> <y> <z> <rumbo°>
            // <cabeceo°> <salida.png> [--stage-layers <máscara>]: una captura de lazadas desde ese
            // ojo y fuera. Capas: 2 núcleo, 4 baldosas, 8 líneas.
            rally::platform::DemoMeasure::StageShot shot;
            double* const values[5] = {&shot.eye.x, &shot.eye.y, &shot.eye.z, &shot.heading_deg,
                                       &shot.pitch_deg};
            bool ok = true;
            for (int n = 0; n < 5; ++n) {
                const char* text = argv[i + 1 + n];
                const std::from_chars_result parsed =
                    std::from_chars(text, text + std::strlen(text), *values[n]);
                ok = ok && parsed.ec == std::errc{} && *parsed.ptr == '\0';
            }
            shot.output = argv[i + 6];
            i += 6;
            for (int k = 1; k + 1 < argc; ++k) {
                if (std::strcmp(argv[k], "--stage-layers") == 0) {
                    const char* text = argv[k + 1];
                    std::from_chars(text, text + std::strlen(text), shot.layers);
                }
            }
            if (!ok) {
                std::fprintf(stderr, "--stage-shot: argumentos\n");
                return 2;
            }
            // --tramo <archivo>: el tramo de la captura (por defecto lazadas), por la misma ruta
            // que el resto de los datos.
            for (int k = 1; k + 1 < argc; ++k) {
                if (std::strcmp(argv[k], "--tramo") == 0) {
                    demo.set_stage_bench_path(rally::platform::resolve_data_arg(arg(k + 1)));
                }
            }
            demo.start_stage_shot(shot);
        } else if (std::strcmp(argv[i], "--bench-speed") == 0 && i + 1 < argc) {
            // Velocidad del recorrido de --bench-stage en km/h (por defecto 60).
            const char* text = argv[++i];
            double kmh = 0.0;
            const std::from_chars_result parsed =
                std::from_chars(text, text + std::strlen(text), kmh);
            if (parsed.ec == std::errc{} && kmh > 0.0) {
                demo.set_stage_bench_speed(kmh);
            }
        } else if (std::strcmp(argv[i], "--stage-layers") == 0 && i + 1 < argc) {
            ++i; // ya leído
        } else if (std::strcmp(argv[i], "--tramo") == 0 && i + 1 < argc) {
            // El juego arranca en el modo tramo con ese .stage (UTF-8); si no vale, lo dice y
            // sigue en la zona.
            // Con --bench-stage solo elige el tramo de la medida (ya leído arriba).
            bool bench_stage = false;
            for (int k = 1; k < argc; ++k) {
                bench_stage = bench_stage || std::strcmp(argv[k], "--bench-stage") == 0 ||
                              std::strcmp(argv[k], "--stage-shot") == 0;
            }
            if (bench_stage) {
                ++i;
            } else {
                demo.use_stage(rally::platform::resolve_data_arg(arg(++i)));
            }
        } else if ((std::strcmp(argv[i], "--car") == 0 ||
                    std::strcmp(argv[i], "--perfiles") == 0) &&
                   i + 1 < argc) {
            ++i; // ya leído
        } else if (std::strcmp(argv[i], "--bot-copiloto") == 0) {
            // El copiloto bot canta las notas del tramo (la tecla F lo cambia en marcha).
            demo.set_bot_copilot(true);
        } else if (std::strcmp(argv[i], "--hide-config") == 0) {
            // La configuración del coche no se dice en pantalla (bloque C de la 2.10).
            demo.set_hide_config(true);
        } else if (std::strcmp(argv[i], "--blind-seed") == 0 && i + 1 < argc) {
            // Semilla de la serie de pruebas a ciegas (M en la zona).
            const char* text = argv[++i];
            std::uint64_t seed = 0;
            const std::from_chars_result parsed =
                std::from_chars(text, text + std::strlen(text), seed);
            if (parsed.ec == std::errc{} && *parsed.ptr == '\0') {
                demo.set_blind_seed(seed);
            }
        }
    }

    // El juego hace de host de la red (127.0.0.1, o todas las interfaces con --abierto), salvo en
    // las medidas (--bench-*).
    bool benchmark = false;
    for (int i = 1; i < argc; ++i) {
        benchmark = benchmark || std::strncmp(argv[i], "--bench-", 8) == 0 ||
                    std::strcmp(argv[i], "--stage-shot") == 0;
    }
    // --perfiles <carpeta> (lote 10): los perfiles de prueba; el primero se aplica ya, sobre lo que
    // dejaron --car, --tramo y las demás. Con las medidas (--bench-*) no vale.
    if (!profiles_folder.empty()) {
        if (benchmark) {
            std::fprintf(stderr, "--perfiles: se ignora con --bench-* y --stage-shot\n");
        } else {
            demo.use_profiles(profiles_folder);
        }
    }
    if (!benchmark) {
        demo.start_host(copilot.open);
    }

    while (!window.should_close()) {
        const std::int64_t frame_ns = pacer.begin_frame();
        perf.begin_frame(frame_ns, pacer.last_wait_ns());
        if ((bench && !bench->update(perf, pacer, demo)) || demo.zone_bench_done()) {
            break;
        }
        // Ajuste del dt al refresco del monitor (N lo desactiva en la demo, para comparar).
        clock.set_snap_period(demo.snap_enabled() ? pacer.snap_period() : 0);
        const rally::platform::FrameSteps steps = clock.advance(frame_ns);
        perf.record_steps(frame_ns, steps);

        window.handle_keys(rally::platform::kContextAll);
        // Pausa y cámara con el mando: los botones de la lectura anterior (handle_keys va antes de
        // leer el mando: un fotograma de retraso).
        demo.set_pad_pressed(driver.pad_pressed());
        demo.handle_keys(pacer, perf);
        driver.set_mouse(demo.mouse_steering(), demo.mouse_full_lock_px(),
                         demo.mouse_capture_allowed());
        driver.set_steer_sensitivity(demo.steer_sensitivity_pct());
        // Con un copiloto conectado y en este PC (127.0.0.0/8; con --abierto puede estar en otro)
        // hay dos papeles: cada uno lee su mando aunque su ventana no tenga el foco.
        driver.gamepads().set_shared(
            rally::platform::two_roles_driver(demo.copilot_connected(), demo.copilot_local()));
        // La entrada se lee una vez por fotograma y vale para todos sus pasos.
        const rally::sim::SimInput input = driver.read(steps.count, demo.paused());
        if (std::string pad_news; driver.gamepads().take_assignment_news(pad_news)) {
            demo.show_pad_news(pad_news);
        }
        if (!benchmark) {
            rally::platform::HeadLookInput look = driver.look();
            look.dt_s = static_cast<double>(frame_ns) * 1e-9;
            demo.update_head_look(look);
        }
        float frame_impact = 0.0f;
        demo.prepare_steps(steps.count);
        for (int i = 0; i < steps.count; ++i) {
            // El contador solo mide alrededor del paso: no toca la simulación.
            perf.begin_step();
            frame_impact = std::max(frame_impact, demo.step(input));
            perf.end_step();
        }
        // Vibración (continua y por el pico de impacto de los pasos del fotograma) y sonido.
        demo.update_feedback(driver.gamepads(), frame_impact, frame_ns);
        // Presenta y recoge los eventos del próximo fotograma.
        demo.draw(steps, frame_ns, pacer, clock, driver, input, frame_impact, perf);
    }
    return 0;
}
