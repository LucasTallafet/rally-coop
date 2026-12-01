#pragma once

#include "game/direction_changes.h"
#include "game/notes.h"

#include <cstdint>
#include <fstream>
#include <string>
#include <string_view>
#include <vector>

namespace rally::io {

// Registro de notas (docs/04, fase 3): un archivo de texto por pasada con una fila por orden
// recibida por el host (también las rechazadas y los borrados). CSV en UTF-8 con BOM: quien lo lea
// con Python usa `utf-8-sig`. Lo escribe la plataforma fuera del paso de simulación; las notas no
// entran en la grabación (.rrec) ni en el CSV de telemetría.
//
// Cabecera: BOM y líneas `# clave=valor` (`# rally notes`, formato, tramo) y la fila de nombres.
// Columnas:
//   step             paso de la simulación en que se aplicó la orden (el mismo que el .rrec)
//   order            curva, peligro, modificador, distancia, borrar o vaciar
//   result           ok, sin nota o no valida
//   note_id          identificador de la nota afectada (vacío si no hay)
//   anchor_s         ancla de la nota afectada, m (3 decimales)
//   note             «3 izquierda se cierra», «H derecha», «cuidado», «baches»: sin la distancia
//   distance         la elegida: «y» (0 m) o metros; vacía si no hay
//   distance_source  rueda o contador (la forma usada)
//   real_distance_m  la distancia real del ancla al siguiente cambio de dirección
//                    (game::real_distance_after); la pone este registro, nunca el juego
//   car_s            `s` del coche en ese paso, m
//   erased           notas quitadas (borrar: 0 o 1; vaciar: todas; con la cola llena, una curva o
//   peligro quita 1)
//   origin           quién dio la orden: `copiloto` (una persona) o `bot` (CopilotBot). Desde el
//                    formato 3; un solo archivo por pasada lleva las dos clases de fila.
// El formato 2 es el mismo sin la columna `origin` (el bot escribía otro archivo,
// `-notas-bot.csv`). `origin` va al final, detrás de `erased`: el 3 es el 2 con una columna más, y
// un lector del 2 por nombre o por posición lee el 3. Un archivo del 2 es todo de personas.
inline constexpr int kNotesLogFormatVersion = 3;

enum class NoteOrigin : std::uint8_t { Copilot, Bot };
const char* note_origin_text(NoteOrigin origin);

std::string notes_log_header(std::string_view stage_name);

// Añade la fila de una orden a `out` (terminada en '\n'). `changes`: direction_changes() del tramo.
void append_notes_log_row(std::uint64_t step, double car_s, const game::NoteOrder& order,
                          const game::NoteApplied& applied,
                          const std::vector<game::DirectionChange>& changes, std::string& out,
                          NoteOrigin origin);

// Escribe cada fila en cuanto llega (una orden es un suceso, ~1 por segundo) y la vuelca: un
// cierre brusco no pierde el registro.
class NotesLog {
public:
    NotesLog() = default;
    NotesLog(const NotesLog&) = delete;
    NotesLog& operator=(const NotesLog&) = delete;

    bool open(const std::string& path, std::string_view header, std::string& error);
    bool is_open() const { return file_.is_open(); }
    // `origin` por defecto Copilot solo hasta que plataforma pase el origen; luego se quita.
    void append(std::uint64_t step, double car_s, const game::NoteOrder& order,
                const game::NoteApplied& applied, const std::vector<game::DirectionChange>& changes,
                NoteOrigin origin = NoteOrigin::Copilot);
    bool close(std::string& error);
    int rows() const { return rows_; }

private:
    std::ofstream file_;
    std::string path_;
    std::string row_;
    int rows_ = 0;
    bool failed_ = false;
};

} // namespace rally::io
