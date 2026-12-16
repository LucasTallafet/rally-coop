#pragma once

#include <string>
#include <vector>

namespace rally::platform {

// La línea de órdenes en UTF-8 (GetCommandLineW + CommandLineToArgvW). El argv de main llega en la
// página de códigos ANSI: con una tilde en la ruta, utf8_path lo leería mal. Mismo orden y mismo
// número que argv; vacío si falla (quien llama usa entonces argv).
std::vector<std::string> command_line_utf8();

// La carpeta del exe en UTF-8 y con la barra final, como GetApplicationDirectory de raylib (que
// la da en ANSI). Solo para buscar archivos: las escrituras siguen con GetApplicationDirectory.
// Vacío si falla.
std::string exe_folder_utf8();

} // namespace rally::platform
