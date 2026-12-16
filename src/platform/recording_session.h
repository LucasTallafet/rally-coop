#pragma once

#include "io/recording.h"
#include "platform/marks.h"
#include "platform/profile.h"
#include "sim/sim_input.h"
#include "sim/sim_world.h"

#include <cstdint>
#include <string>
#include <string_view>

namespace rally::platform {

// Grabación de la partida: empieza al construir el mundo y termina al reiniciarlo o al salir.
// Escribe grabaciones/AAAAMMDD-HHMMSS.rrec junto al exe (con -2, -3... si el nombre ya
// existe). Reserva al empezar sitio para 30 minutos y, si se llena, amplía en prepare(),
// fuera del paso. Mientras graba, queda registrada para el guardado de emergencia
// (io/crash_save.h): si salta un RALLY_CHECK, se escribe marcada como incompleta.
class RecordingSession {
public:
    static constexpr int kReservedMinutes = 30;

    RecordingSession() = default;
    ~RecordingSession();
    RecordingSession(const RecordingSession&) = delete;
    RecordingSession& operator=(const RecordingSession&) = delete;

    // Con el mundo ya construido a partir de `desc` (de él sale el hash de la zona).
    // `settings`: los ajustes de la plataforma al empezar (RecordingHeader::settings).
    // `actions_text`: el texto de data/game/actions.txt (vacío: sin acciones).
    void start(const sim::WorldDesc& desc, const sim::SimWorld& world, const std::string& car_text,
               const std::string& settings, const std::string& actions_text,
               const RecordingTag& tag = {});
    // Antes de los pasos del fotograma.
    void prepare(int steps) { recorder_.ensure_capacity(steps); }
    // Tras cada paso simulado, con su entrada.
    void record(const sim::SimInput& input) { recorder_.append(input); }
    // El grabador, para los eventos de acción (platform/action_driver).
    io::Recorder* recorder() { return &recorder_; }
    // Escribe el archivo con el hash final de `world` y el de la línea de tiempo de las acciones
    // (ActionDriver::timeline_hash; 0 sin acciones). Nada si no hay pasos.
    void finish(const sim::SimWorld& world, std::uint64_t actions_hash);

    bool active() const { return recorder_.active(); }
    const std::string& name() const { return name_; } // nombre del archivo, sin carpeta
    std::uint64_t steps() const { return recorder_.steps(); }
    // Último error al escribir (vacío si ninguno).
    const std::string& error() const { return error_; }

    // La ruta de un archivo hermano de la grabación (UTF-8, en la carpeta de las grabaciones y con
    // su nombre sin .rrec): sibling_path("-notas.csv"), sibling_path("-marcas.csv"). Sin grabación,
    // «partida». Es la única forma de calcularla (recording_sibling_name).
    std::string sibling_path(std::string_view suffix) const;
    // El perfil de prueba con el que empezó (vacío sin perfil).
    const std::string& profile_name() const { return tag_.profile_name; }
    // Apunta una marca del conductor en <grabación>-marcas.csv (platform/marks). Sin grabación
    // activa
    // (--golden) no hace nada: NoFile.
    MarkOutcome mark(const MarkInput& input, int& number, std::string& error) {
        return active() ? marks_.add(input, number, error) : MarkOutcome::NoFile;
    }

private:
    io::Recorder recorder_;
    std::string name_;
    std::string path_;
    std::string error_;
    MarkLog marks_;    // las marcas de esta grabación (start() lo reinicia)
    RecordingTag tag_; // el perfil de prueba con el que empezó (lote 10); sin perfil: no vale
};

} // namespace rally::platform
