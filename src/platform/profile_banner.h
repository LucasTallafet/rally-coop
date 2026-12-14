#pragma once

#include <string>
#include <string_view>
#include <vector>

namespace rally::platform {

// Parte `text` por palabras en líneas de como mucho `max_width` px a `font_size` (ui_text:
// fit_text), como mucho `max_lines`. Nunca corta una palabra salvo que una sola no quepa en una
// línea. Si el texto no cabe en `max_lines`, la última línea acaba en «...». Sin raylib.
std::vector<std::string> wrap_text(std::string_view text, int font_size, int max_width,
                                   int max_lines);

} // namespace rally::platform
