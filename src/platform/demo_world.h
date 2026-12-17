#pragma once

#include "io/recording.h"
#include "net/host.h"
#include "platform/action_driver.h"
#include "platform/demo_part.h"
#include "platform/notes_host.h"
#include "platform/recording_session.h"
#include "platform/stage_hud.h"
#include "platform/stage_scene.h"
#include "platform/tablet_host.h"
#include "platform/zone_draw.h"

#include <memory>
#include <string>
#include <string_view>

namespace rally::platform {

// Lee y comprueba la grabación de --golden; false con el motivo si no vale.
bool read_golden_recording(const std::string& path, io::Recording& recording, std::string& error);

// Archivo del coche por defecto: data/cars/mid_awd_turbo.car, buscado desde la carpeta del exe
// hacia arriba (así F5 relee el del repositorio). Vacío si no está.
std::string default_car_path();
// Un archivo de datos del repositorio (`relative` desde la raíz, por ejemplo
// "data/game/actions.txt"), buscado desde la carpeta del exe hacia arriba. Vacío si no está.
std::string find_data_file(const std::string& relative);
// Un archivo que da el jugador por la línea de órdenes (--tramo): tal cual si existe (directorio
// actual o ruta absoluta); si no, buscado desde la carpeta del exe hacia arriba; si tampoco, tal
// cual (el error dice lo que se escribió).
std::string resolve_data_arg(const std::string& arg);
// La carpeta del exe en UTF-8 desde la que se buscan los datos (la de GetApplicationDirectory, que
// llega en ANSI, no sirve para rutas con tildes).
std::string search_start_dir();

// Mundo y grabación de la demo: la descripción según el modo (zona o recinto), la construcción y
// el reinicio (cada mundo nuevo cierra la grabación de la partida y empieza otra,
// grabaciones/AAAAMMDD-HHMMSS.rrec junto al exe), el coche (F5 lo relee, F8 pasa a la
// configuración siguiente; si el archivo tiene un error, lo dice con su línea y sigue el
// anterior), las ayudas que cambian la simulación (F6, F2), la dirección con ratón (F7), los
// ajustes del jugador (ajustes.txt junto al exe, tras 0,5 s sin cambios y al salir) y el dibujo
// de la escena (suelo de la zona o recinto, cuerpos y coche).
class DemoWorld final : public DemoPart {
public:
    // Lee el coche (aborta con el motivo si no se puede) y ajustes.txt.
    DemoWorld(DemoContext& ctx, std::string car_path);
    // --golden: el coche y la descripción de la grabación; ajustes por defecto, sin grabar.
    DemoWorld(DemoContext& ctx, const io::Recording& recording);
    ~DemoWorld() override;
    DemoWorld(const DemoWorld&) = delete;
    DemoWorld& operator=(const DemoWorld&) = delete;

    // Descripción del mundo según el modo y los ajustes.
    void describe(DemoContext& ctx) const;
    // Termina la grabación del mundo actual y construye uno nuevo con su grabación.
    void reset(DemoContext& ctx);
    // Antes de los pasos del fotograma: deja sitio en la grabación (fuera del paso).
    void prepare_steps(DemoContext& ctx, int count);
    // Un paso de 1/240 s, grabado (no en pausa: lo mira el compositor).
    void step(DemoContext& ctx, const sim::SimInput& input);

    // El juego hace de host (lote 3): escucha en 127.0.0.1, publica el mundo en cada reset() y,
    // tras los pasos de cada fotograma, manda el estado del coche al copiloto conectado. La red
    // solo lee la simulación. Si el puerto está ocupado, lo dice y el juego sigue sin copiloto.
    // `open` (--abierto, lote 10): escucha en todas las interfaces en lugar de solo en 127.0.0.1.
    void start_host(DemoContext& ctx, bool open = false);

    // --bot-copiloto: el copiloto bot de las notas empieza encendido (la tecla F lo cambia).
    void set_bot_enabled(bool enabled) { notes_.set_bot_enabled(enabled); }

    // --perfiles <carpeta> (lote 10): carga los perfiles, aplica el primero y deja las teclas 8 y
    // 9 para recorrerlos. Si la carpeta no vale, lo dice (con las dos carpetas) y el juego sigue
    // sin perfiles.
    void start_profiles(DemoContext& ctx, const std::string& folder_arg);

    void handle_keys(DemoContext& ctx, FramePacer& pacer, PerfCounter& perf) override;
    void after_steps(DemoContext& ctx, Gamepads& pads, float frame_impact,
                     std::int64_t frame_ns) override;
    void begin_frame(DemoContext& ctx, const DemoFrame& frame) override;
    void draw_3d(DemoContext& ctx, const DemoFrame& frame) override;

private:
    void reload_car(DemoContext& ctx);
    void next_car(DemoContext& ctx);
    bool load_car(DemoContext& ctx, const std::string& path, const char* key);
    void load_settings(DemoContext& ctx);
    void save_settings(DemoContext& ctx);
    void read_poses(DemoContext& ctx);
    void handle_aid_keys(DemoContext& ctx, std::uint8_t context);
    // La tecla o el botón de marca (lote 11): una fila en <grabación>-marcas.csv, el aviso de 1 s y
    // el pitido.
    void mark_moment(DemoContext& ctx);
    void handle_profile_keys(DemoContext& ctx, std::uint8_t context);
    // Aplica el perfil `index` (todo o nada) y pide una sola reconstrucción; false con el error
    // en pantalla.
    bool apply_profile_index(DemoContext& ctx, int index);
    PlayState play_state(const DemoContext& ctx) const;
    RecordingTag profile_tag(const DemoContext& ctx) const;
    void update_profile_indicator(DemoContext& ctx);
    void show_tablet_order(DemoContext& ctx, const TabletApplied& applied);
    void prepare_stage(DemoContext& ctx);
    void publish_world(DemoContext& ctx);
    void update_network(DemoContext& ctx);
    void update_bot_message(DemoContext& ctx);

    DemoContext& ctx_;
    std::string car_text_;      // va a la cabecera de las grabaciones
    std::string settings_path_; // UTF-8
    PlayerSettings
        base_settings_; // ajustes.txt tal como se cargó (lo que un perfil no pisa al guardar)
    std::string profile_shown_; // el indicador fijo que se ve del perfil
    ZoneDraw zone_draw_;
    StageScene stage_scene_;   // el tramo dibujado (modo tramo)
    StageEvents stage_events_; // contadores de la pasada vistos, para los mensajes
    RecordingSession recording_;
    ActionDriver actions_;            // máquina de acciones (la tablet del copiloto)
    std::unique_ptr<net::Host> host_; // null sin red (--golden, --bench-*, puerto ocupado)
    net::TabletState tablet_;         // lo que el copiloto ve de la tablet (no se reinicia)
    NotesSession notes_;              // la cola de notas del copiloto y su registro (lote 7)
    bool copilot_connected_ = false;
    enum class BotShown : std::uint8_t { Off, Active, Waiting };
    BotShown bot_shown_ = BotShown::Off; // el mensaje fijo que se ve del bot
    int reset_presses_seen_ = 0;
    std::int64_t net_published_ns_ = 0;
};

} // namespace rally::platform
