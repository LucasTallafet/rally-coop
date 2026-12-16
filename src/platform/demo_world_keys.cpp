#include "platform/demo_world_keys.h"

namespace rally::platform {

namespace {

constexpr std::uint8_t a(WorldAction action) { return static_cast<std::uint8_t>(action); }

// order: el puesto de la fila en su bloque de la ayuda y del documento (de 10 en 10, como
// estaban en la tabla única antes de la tarea P1a).
constexpr KeyBinding kRows[] = {
    {a(WorldAction::SteerAssist),
     {chord(Key::F6), {}},
     kNoAction,
     {},
     PadControl::None,
     kContextAll,
     KeyBlock::Drive,
     90,
     "Ayuda de dirección",
     "la activa o la quita; limita las ruedas delanteras al ángulo de máximo agarre desde "
     "30 km/h; reconstruye el "
     "mundo y empieza otra grabación; se guarda en ajustes.txt",
     true},
    {a(WorldAction::Gearbox),
     {chord(Key::F2), {}},
     kNoAction,
     {},
     PadControl::None,
     kContextAll,
     KeyBlock::Drive,
     100,
     "Caja: automática / secuencial",
     "reconstruye el mundo y empieza otra grabación; se guarda en ajustes.txt",
     true},
    {a(WorldAction::SteerDevice),
     {chord(Key::F7), {}},
     kNoAction,
     {},
     PadControl::None,
     kContextAll,
     KeyBlock::Drive,
     110,
     "Dirección: teclado / ratón",
     "con ratón, el desplazamiento horizontal es el volante (cursor capturado; se suelta en "
     "pausa o al perder el foco y el volante vuelve al centro); A/D no giran; no reconstruye el "
     "mundo; se guarda en ajustes.txt"},
    {a(WorldAction::SensitivityDown),
     {chord(Key::Four), {}},
     a(WorldAction::SensitivityUp),
     {chord(Key::Five), {}},
     PadControl::None,
     kContextAll,
     KeyBlock::Drive,
     120,
     "Sensibilidad del stick: menos / más",
     "10 % por pulsación, de 50 a 150 % (100 % es la curva de siempre; menos, más fina al "
     "centro; más, más lineal); solo el stick (el ratón y el teclado no la usan); no reconstruye "
     "el mundo; se guarda en ajustes.txt"},
    {a(WorldAction::Abs),
     {chord(Key::One), {}},
     kNoAction,
     {},
     PadControl::None,
     kContextAll,
     KeyBlock::Drive,
     130,
     "ABS: sí / no",
     "frena cada rueda cerca de su máximo agarre y no actúa por debajo de 6 km/h ni con el freno "
     "de mano; reconstruye el mundo y empieza otra grabación; se guarda en ajustes.txt",
     true},
    {a(WorldAction::TractionControl),
     {chord(Key::Two), {}},
     kNoAction,
     {},
     PadControl::None,
     kContextAll,
     KeyBlock::Drive,
     140,
     "Control de tracción: no / bajo / alto",
     "limita el deslizamiento de las ruedas motrices quitando par al motor; reconstruye el mundo y "
     "empieza otra grabación; se guarda en ajustes.txt",
     true},
    {a(WorldAction::Suspension),
     {chord(Key::Three), {}},
     kNoAction,
     {},
     PadControl::None,
     kContextAll,
     KeyBlock::Drive,
     150,
     "Suspensión: blanda / media / dura",
     "la misma altura en parado en las tres; reconstruye el mundo y empieza otra grabación; se "
     "guarda en ajustes.txt",
     true},
    {a(WorldAction::ReloadCar),
     {chord(Key::F5), {}},
     kNoAction,
     {},
     PadControl::None,
     kContextAll,
     KeyBlock::General,
     40,
     "Releer el archivo del coche",
     "reconstruye el mundo con el coche en el punto de recolocación más cercano (en el recinto, "
     "en su salida); si el archivo tiene un error, lo muestra con su línea y sigue el coche "
     "anterior",
     true},
    {a(WorldAction::NextCar),
     {chord(Key::F8), {}},
     kNoAction,
     {},
     PadControl::None,
     kContextAll,
     KeyBlock::General,
     50,
     "Configuración siguiente",
     "mid_awd_turbo, front_awd_turbo_5cyl, front_rwd_na y front_awd_turbo_groupa, por turnos, "
     "de la carpeta del coche; reconstruye el mundo; a ciegas o con --hide-config, la pantalla "
     "no dice cuál",
     true},
    {a(WorldAction::ResetWorld),
     {chord(Key::Backspace), {}},
     kNoAction,
     {},
     PadControl::None,
     kContextAll,
     KeyBlock::General,
     60,
     "Reiniciar el mundo",
     "cierra la grabación y empieza otra",
     true},
    {a(WorldAction::BotCopilot),
     {chord(Key::F), {}},
     kNoAction,
     {},
     PadControl::None,
     kContextStage,
     KeyBlock::Debug,
     230,
     "Copiloto bot de las notas: sí / no",
     "solo en el modo tramo: canta las notas del tramo a partir de su geometría, por el mismo "
     "camino que un copiloto (rally.exe --bot-copiloto lo enciende al arrancar); al encenderlo "
     "se vacía la cola; con un copiloto conectado no canta y la pantalla lo dice; las notas "
     "quedan en la carpeta grabaciones, en el registro de la partida (-notas.csv), junto a las "
     "de un copiloto: la columna origin dice si cada orden fue del bot o de una persona; no se "
     "guarda en ajustes.txt"},
    {a(WorldAction::Mark),
     {chord(Key::Enter), {}},
     kNoAction,
     {},
     PadControl::FaceEast,
     kContextAll,
     KeyBlock::Recording,
     30,
     "Marcar este momento",
     "apunta el paso, la s y la t del tramo, la velocidad y el perfil en una fila de "
     "grabaciones/<grabación>-marcas.csv, junto a la grabación, y avisa un segundo con «marca N» y "
     "un pitido; vale en marcha, en pausa, en la zona, en el tramo y a ciegas; no entra en la "
     "grabación ni en la simulación; sin pasos simulados no marca; con el mando llega unos 4 pasos "
     "tarde"},
};

} // namespace

const KeyTable kWorldKeys{"mundo", kRows, static_cast<std::uint8_t>(WorldAction::Count)};

} // namespace rally::platform
