#pragma once

#include <cstdint>
#include <string>
#include <string_view>

namespace rally::platform {

// Marcas del conductor (lote 11, tarea marca): una tecla (Intro) o un botón (Este) que apunta el
// momento exacto en `grabaciones/<grabación>-marcas.csv`, junto al .rrec, sin tocar la simulación
// ni la grabación. Sin raylib ni SDL: se prueba sin ventana. Lo único que lee del mundo es el
// estado del último paso simulado, nunca la pose interpolada del dibujo.

// Lo que se apunta en una marca.
struct MarkInput {
    std::uint64_t step =
        0; // telemetry().step: 1 tras el primer paso (la columna `step` de rally_replay)
    bool in_stage = false;  // hay tramo: sin él `s` y `t` van vacíos
    double s = 0.0;         // metros a lo largo del tramo
    double t = 0.0;         // metros a lo ancho
    double speed_mps = 0.0; // m/s; en el archivo, km/h
    std::string profile;    // nombre del perfil de prueba activo, o vacío
};

// Cabecera: «# format=1» y las columnas paso,s,t,kmh,perfil,numero.
std::string mark_csv_header();
// Una fila (con salto de línea). `s` y `t` con 3 decimales y `kmh` con 1, con punto decimal
// (independiente del locale); `perfil` entre comillas si lleva comas o comillas.
std::string mark_csv_row(const MarkInput& input, int number);

// Nombre del archivo hermano de una grabación: «20261216-101010.rrec» + «-marcas.csv» →
// «20261216-101010-marcas.csv». Sin nombre (--golden, sin grabación): «partida» + sufijo. Es el
// cálculo que usan las notas del copiloto y las marcas.
std::string recording_sibling_name(std::string_view recording_name, std::string_view suffix);

enum class MarkOutcome : std::uint8_t {
    Written,
    NoSteps, // paso 0: la grabación no se escribirá (RecordingSession::finish), no hay momento que
             // marcar
    NoFile,  // sin ruta: no hay grabación
    Error,
};

// El archivo de marcas de una grabación. start() lo deja a cero (contador 0, sin crear nada);
// la primera marca crea el archivo con su cabecera y las demás añaden filas. Sin marcas, no hay
// archivo. No fuerza el volcado a disco (corre en el hilo principal mientras se conduce: lo que
// ya está en la caché del sistema no se pierde si se cierra el juego).
class MarkLog {
public:
    // `path` en UTF-8, vacío: sin archivo.
    void start(std::string path);
    // Añade una fila. Con Written, `number` es su número (1, 2, 3...). Con Error, `error` dice por
    // qué y el contador no avanza.
    MarkOutcome add(const MarkInput& input, int& number, std::string& error);
    int count() const { return count_; }
    const std::string& path() const { return path_; }

private:
    std::string path_;
    int count_ = 0;
};

} // namespace rally::platform
