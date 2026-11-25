#pragma once

#include <filesystem>
#include <string>

// Rutas de los datos del repositorio, sin raylib (para probarlas sin ventana).
namespace rally::platform {

// Ruta de una cadena UTF-8 (raylib da la carpeta del exe en UTF-8).
inline std::filesystem::path utf8_path(const std::string& text) {
    return std::filesystem::path(std::u8string(text.begin(), text.end()));
}

// Busca `relative` (por ejemplo "data/stages/lazadas.stage") en `start_dir` y en sus carpetas
// superiores, hasta 8 niveles. Devuelve la ruta en UTF-8 o vacío si no está.
std::string find_upwards(const std::string& start_dir, const std::string& relative);

// La ruta de un archivo que da el jugador (--tramo): tal cual si existe (directorio actual o
// ruta absoluta); si no, la de find_upwards desde `start_dir`; y si tampoco, tal cual, para que
// el error diga lo que se escribió.
std::string resolve_data_path(const std::string& arg, const std::string& start_dir);

} // namespace rally::platform
