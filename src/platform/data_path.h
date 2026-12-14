#pragma once

#include <filesystem>
#include <string>

// Rutas de los datos del repositorio, sin raylib (para probarlas sin ventana).
namespace rally::platform {

// Ruta de una cadena UTF-8. OJO: GetApplicationDirectory de raylib y argv de main llegan en la página
// de códigos ANSI, no en UTF-8: la plataforma usa platform/utf8_args para la carpeta del exe y los
// argumentos que son rutas.
inline std::filesystem::path utf8_path(const std::string& text) {
    return std::filesystem::path(std::u8string(text.begin(), text.end()));
}

// Busca `relative` (por ejemplo "data/stages/lazadas.stage") en `start_dir` y en sus carpetas
// superiores, hasta 8 niveles. Devuelve la ruta en UTF-8 o vacío si no está.
std::string find_upwards(const std::string& start_dir, const std::string& relative);

// La ruta de un archivo que da el jugador (--tramo, --car, --perfiles y las claves coche y tramo de
// un perfil: una sola regla). En orden: la ruta tal cual si existe (absoluta, o relativa a la
// carpeta actual: entonces se devuelve ABSOLUTA, para que F5 y K la relean aunque cambie la carpeta
// actual); si no, la de find_upwards desde `start_dir`; y si tampoco, tal cual, para que el error
// diga lo que se escribió (missing_path_message).
std::string resolve_data_path(const std::string& arg, const std::string& start_dir);

// El error de una ruta que no se encuentra: la escrita, la carpeta actual (donde se probó tal
// cual) y la carpeta desde la que se buscó hacia arriba. No resuelve nada.
std::string missing_path_message(const std::string& arg, const std::string& start_dir);

} // namespace rally::platform
