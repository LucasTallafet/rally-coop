#pragma once

#include "platform/input_shaping.h"
#include "platform/seat.h"
#include "sim/steer_assist.h"

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace rally::platform {

// Ajustes del jugador: ajustes.txt junto al exe (lo crea la 2.4b; la 2.5b y la 2.8 añaden
// claves). Texto `clave = valor`, comentarios con '#', enteros con std::from_chars (no depende
// del idioma de Windows) o, en las claves con nombres, una palabra de su lista. Es un archivo del
// jugador, no un dato de la simulación: una clave desconocida, repetida o un valor mal escrito o
// fuera de su rango no abortan; dan un aviso con la línea y la clave se queda con su valor por
// defecto (la repetida, con el primero). Excepción (lote 10): bufer_red_ms fuera de 60..150 se
// acota al límite más cercano y avisa. Una clave que falta toma su valor por defecto sin avisar.
// Dispositivo de dirección en PC (tarea 2.5b). El mando, si hay uno conectado, se mezcla igual con
// los dos. No es de la simulación: la simulación solo ve el modo del eje (digital o analógico).
enum class SteerDevice : int { Keyboard = 0, Mouse = 1 };

// Píxeles de desplazamiento horizontal del ratón para llevar el volante al tope: de partida, 400
// (se ajusta en la 2.10; la 2.8 añade la sensibilidad en pantalla).
inline constexpr int kMouseFullLockPxDefault = 400;
inline constexpr int kMouseFullLockPxMin = 50;
inline constexpr int kMouseFullLockPxMax = 5000;

// Búfer de interpolación del copiloto (lote 10, docs/05: 60-150 ms). 0 = automático.
inline constexpr int kNetworkBufferMinMs = 60;
inline constexpr int kNetworkBufferMaxMs = 150;

struct PlayerSettings {
    SeatOffsetCm seat;
    // Ayuda de dirección (D1: activada por defecto). Cambia la simulación: va en la descripción
    // del mundo y cambiarla lo reconstruye.
    bool steer_assist = true;
    SteerDevice steer_device = SteerDevice::Keyboard;
    // Caja secuencial (tarea 2.6; automática por defecto). Cambia la simulación: va en la
    // descripción del mundo (DriverAids::gearbox) y cambiarla lo reconstruye.
    bool sequential = false;
    // ABS, control de tracción y suspensión (tarea 2.8, teclas 1, 2 y 3). Cambian la simulación:
    // van en la descripción del mundo (DriverAids) y cambiarlos lo reconstruye. El juego arranca
    // sin ABS desde el lote 3 (antes iba activado, como en los ajustes base del protocolo de
    // manejo); la clave se sigue guardando en ajustes.txt como las demás ayudas.
    bool abs = false;
    sim::TractionControl traction = sim::TractionControl::Off;
    sim::SuspensionSetting suspension = sim::SuspensionSetting::Medium;
    int mouse_full_lock_px = kMouseFullLockPxDefault;
    // Sensibilidad de la dirección del stick en % (tarea 2.8, teclas 4 y 5; 50..150): la
    // linealidad de su curva (platform/input_shaping). No es de la simulación: ni reconstruye el
    // mundo ni cambia la grabación en curso; la cabecera de cada grabación guarda el valor con el
    // que empieza (recording_settings_text).
    int steer_sensitivity_pct = kSteerSensitivityDefaultPct;
    // Movimiento de la cabeza (tarea 2.7, F9; activado por defecto) y volumen general en % (F4).
    // Solo presentación: ni reconstruyen el mundo ni van en la grabación.
    bool head_motion = true;
    int volume_pct = 100;
    // bufer_red_ms (lote 10): el búfer de interpolación del coche remoto, en ms; 0 = automático
    // («auto», por defecto). Solo lo usa la ventana del copiloto, que lee ajustes.txt al
    // arrancar y nunca lo escribe: se cambia con el juego cerrado (el host reescribe el archivo
    // con lo que cargó). Presentación pura: ni reconstruye el mundo ni va en la grabación.
    int network_buffer_ms = 0;
    bool operator==(const PlayerSettings&) const = default;
};

struct SettingsWarning {
    int line = 0; // 1 la primera
    std::string message;
};

inline constexpr std::string_view kSettingsFileName = "ajustes.txt";

PlayerSettings parse_settings(std::string_view text, std::vector<SettingsWarning>& warnings);
// El valor fijo para Copilot::set_fixed_buffer: «auto» da nullopt y un número n, n / 1000 (s).
std::optional<double> network_buffer_override(const PlayerSettings& settings);
// Ajustes de la plataforma que van en la cabecera de la grabación (RecordingHeader::settings):
// los de la dirección que no son de la simulación (dispositivo, sensibilidad del ratón y
// sensibilidad del stick), en el mismo formato que ajustes.txt. La ayuda va en la descripción del
// mundo, no aquí.
std::string recording_settings_text(const PlayerSettings& settings);
std::string format_settings(const PlayerSettings& settings);

// Las ayudas que cambian la simulación, tal como van en WorldDesc::aids.
sim::DriverAids driver_aids(const PlayerSettings& settings);
// Teclas 2 y 3: no > bajo > alto > no; blanda > media > dura > blanda.
sim::TractionControl next_traction(sim::TractionControl traction);
sim::SuspensionSetting next_suspension(sim::SuspensionSetting suspension);
std::string_view traction_name(sim::TractionControl traction);
std::string_view suspension_name(sim::SuspensionSetting suspension);
// Línea de F3: «ayudas: dirección sí, ABS sí, control alto, suspensión blanda».
std::string aids_summary(const PlayerSettings& settings);

// Quita los espacios, tabuladores y '\r' de los extremos (lo que usa ajustes.txt; los perfiles de
// prueba lo reutilizan).
std::string_view trim_text(std::string_view s);

// Teclas 4 / 5: la sensibilidad un paso (10 %) por debajo (dir < 0) o por encima (dir > 0), en
// múltiplos de 10 (desde 75, + da 80 y - da 70), con tope en 50 y en 150.
int next_sensitivity_pct(int sensitivity_pct, int dir);

// F4: el volumen siguiente de la serie 100, 70, 40, 0 (y vuelta a 100). Desde un valor que no
// está en la serie (escrito a mano), el siguiente por debajo.
int next_volume_pct(int volume_pct);

// Cuándo guardar: tras kSettingsSaveDelayNs sin cambios, para no escribir en cada repetición de
// una tecla mantenida. Al salir se guarda si queda algo pendiente (dirty). Tiempos en ns de
// cualquier reloj monótono.
inline constexpr std::int64_t kSettingsSaveDelayNs = 500'000'000;

// Quién es esta instancia de rally.exe. Las dos corren junto al mismo exe y comparten ajustes.txt:
// el juego (Host) lo escribe; la ventana del copiloto (--copiloto, lote 3 §2.8) lo lee, si acaso,
// pero nunca lo escribe.
enum class InstanceRole : std::uint8_t { Host, Copilot };

// Guarda ajustes.txt (`path`, UTF-8) de golpe (io::write_file_atomic). Con el papel de copiloto no
// escribe nada y devuelve false con `error` vacío; si el host no puede escribir, false con el
// motivo en `error`.
bool save_settings_file(const std::string& path, const PlayerSettings& settings, InstanceRole role,
                        std::string& error);

class SettingsSaver {
public:
    void changed(std::int64_t now_ns);
    // Hay un cambio sin guardar y lleva kSettingsSaveDelayNs quieto.
    bool due(std::int64_t now_ns) const;
    bool dirty() const { return dirty_; }
    // Tras intentar guardar (bien o mal): un fallo no se reintenta hasta el siguiente cambio.
    void saved() { dirty_ = false; }

private:
    bool dirty_ = false;
    std::int64_t last_change_ns_ = 0;
};

} // namespace rally::platform
