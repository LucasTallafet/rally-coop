#pragma once

#include "io/recording.h"
#include "sim/sim_world.h"

#include <cstdint>
#include <string>

namespace rally::io {

// Repetición sin bucle ni ventana: construye el mundo de la cabecera y aplica cada entrada
// grabada a su paso. Necesita un JoltRuntime vivo.

// Construye y sella el mundo de la grabación. Con acciones, la repetición construye la máquina
// con la tabla de la cabecera (no la de data/game), MachineSetup{} y setup.car =
// car_state_from(mundo recién construido); aplica los eventos de cada paso antes de simularlo y
// llama a advance(car_state_from) después. Un evento mal puesto (validate_events) es un
// problema, no un aborto. false (con el motivo) si la descripción no
// es válida.
bool build_world(const Recording& recording, sim::SimWorld& world, std::string& error);

// Tiempo cronometrado del pie de la grabación: la mejor vuelta completa en pasos, o -1.
std::int64_t timed_steps(const sim::SimWorld& world);
// Pasada por la carretera del pie: la última completa, sus recolocaciones y cuántas hay.
RoadResult road_result(const sim::SimWorld& world);
// Pasada por el tramo del pie: pasos de la salida a la meta (-1 si no ha pasado alguna o no hay
// tramo), recolocaciones y atajos.
StageResult stage_result(const sim::SimWorld& world);

struct ReplayResult {
    bool ran = false;    // se pudo repetir (si no, `problem` dice por qué)
    std::string problem; // primer problema; vacío si todo cuadra
    std::uint64_t steps = 0;
    std::uint64_t hash = 0;        // SimWorld::state_hash tras el último paso
    std::int64_t timed_steps = -1; // mejor vuelta repetida, en pasos (-1 si ninguna)
    RoadResult road;               // pasada por la carretera repetida
    // La grabación es de otra kSimVersion: se repite, pero no se compara el hash (salvo con
    // `compare_other_version`).
    bool version_mismatch = false;
    // Aviso de versión distinta (vacío si coincide). No es un problema: con
    // `compare_other_version` la repetición compara igualmente.
    std::string warning;
    // La zona de pruebas de la grabación no es la de este build (otro hash de la zona): se
    // repite, pero no se compara el hash final.
    bool zone_mismatch = false;
    // El suelo del tramo de la grabación no es el de este build (otro stage_ground_hash en la
    // cabecera): se repite, pero no se compara el hash final.
    bool stage_mismatch = false;
    StageResult stage; // pasada por el tramo repetida (para compararla con la del pie)
    // Grabación incompleta (guardada al saltar un RALLY_CHECK): se repite hasta su último
    // paso y no hay hash con el que comparar.
    bool incomplete = false;
    // La grabación lleva acciones (texto no vacío, formato 7): se repitió con la máquina y
    // `actions_hash` es su ActionMachine::timeline_hash. Sin acciones, false y 0, y el hash de
    // acciones del pie no se compara.
    bool actions_ran = false;
    std::uint64_t actions_hash = 0;
    // Hash y pasos iguales a los del pie, y el de la línea de tiempo de las acciones si las hay
    // (solo si es completa y de la misma versión).
    bool hash_ok = false;
};

// Recibe el mundo tras cada paso de una repetición (por ejemplo, para escribir la telemetría).
// Solo lee.
class StepObserver {
public:
    virtual void after_step(const sim::SimWorld& world) = 0;

protected:
    ~StepObserver() = default;
};

// Con `observer`, la repetición enciende la captura de la telemetría (no cambia el resultado)
// y lo llama tras cada paso. Con otra kSimVersion en la grabación, por defecto no se compara el
// hash (`problem` lo dice); con `compare_other_version` se compara igualmente y la diferencia
// queda solo en `version_mismatch` y `warning`. Así lo usa el test que demuestra que las
// grabaciones antiguas siguen dando lo que dieron.
ReplayResult replay(const Recording& recording, StepObserver* observer = nullptr,
                    bool compare_other_version = false);

// Repite la grabación y le pone la versión actual de la simulación y el pie que da (pasos,
// hash y completa); desde el formato 3, también el formato actual de la descripción del mundo,
// con su contenido (sin ayudas si no las llevaba). Solo para grabaciones sintéticas de tests: una
// grabación real de otra versión no tiene por qué dar el mismo recorrido.
// Con `keep_format` (lote 10) la grabación conserva su formato y su cabecera (mundo, zona y suelo
// del tramo): solo cambian `sim_version` y el pie. Lo usa la herramienta que reescribe
// tests/data/recordings cuando cambia la física (tests/io/test_rewrite_recordings.cpp).
ReplayResult rewrite_footer(Recording& recording, bool keep_format = false);

} // namespace rally::io
