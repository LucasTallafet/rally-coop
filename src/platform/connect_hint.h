#pragma once

#include <string>
#include <string_view>

namespace rally::platform {

// Qué decirle a quien abre `--copiloto` cuando no conecta (lote 10). Con UDP, ENet no avisa de un
// puerto cerrado ni de un cortafuegos: el estado se queda en «sin conexión, reintentando». La
// pista sale tras kConnectHintAfterS segundos sin haber conectado nunca. Puro.
inline constexpr double kConnectHintAfterS = 5.0;

struct ConnectHintInput {
    bool server_local = true;    // el host está en este PC (Copilot::server_local tras connect)
    bool ever_connected = false; // ya conectó alguna vez desde que se abrió la ventana
    double waited_s = 0.0;       // segundos desde que se abrió el socket
};

// Vacío antes de kConnectHintAfterS o si ya conectó alguna vez. Con el host en este PC no habla
// de --abierto ni del cortafuegos.
std::string connect_hint(const ConnectHintInput& input);

// connect devolvió false. `error` es el de la red, tal cual (no se compara con sus textos); con un
// nombre (no una IP) se añade qué comprobar. Cierra y vuelve a abrir: no hay reintento.
std::string connect_failed_message(std::string_view address, bool is_name, std::string_view error);

} // namespace rally::platform
