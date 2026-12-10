#include "platform/connect_hint.h"

namespace rally::platform {

std::string connect_hint(const ConnectHintInput& input) {
    if (input.ever_connected || input.waited_s < kConnectHintAfterS) {
        return {};
    }
    if (input.server_local) {
        return "no conecta: ¿está abierto el juego que conduce? Comprueba el puerto.";
    }
    return "no conecta: comprueba la dirección y el puerto, el cortafuegos de Windows en el PC "
           "que conduce y que el juego esté abierto con --abierto.";
}

std::string connect_failed_message(std::string_view address, bool is_name, std::string_view error) {
    std::string out =
        "red: no se puede conectar con «" + std::string(address) + "»: " + std::string(error) + ".";
    if (is_name) {
        out += " Comprueba que Tailscale esté activo en los dos PC o usa la IP de tailscale ip -4.";
    }
    out += " Cierra y vuelve a abrir el copiloto.";
    return out;
}

} // namespace rally::platform
