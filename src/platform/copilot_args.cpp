#include "platform/copilot_args.h"

#include "net/address.h"

#include <algorithm>
#include <charconv>
#include <cstring>
#include <string_view>
#include <system_error>

namespace rally::platform {

namespace {

// «1280x720»: dos enteros sin signo separados por una «x» minúscula, dentro de los límites.
bool parse_window_size(std::string_view text, int& width, int& height, std::string& error) {
    const std::string quoted = "«" + std::string(text) + "»";
    const std::size_t x = text.find('x');
    if (x == std::string_view::npos) {
        error = "tamaño de ventana no válido en " + quoted +
                " (se escribe ancho x alto, p. ej. 1280x720)";
        return false;
    }
    const std::string_view a = text.substr(0, x);
    const std::string_view b = text.substr(x + 1);
    const auto number = [](std::string_view part, int& value) {
        const std::from_chars_result r =
            std::from_chars(part.data(), part.data() + part.size(), value);
        return !part.empty() && r.ec == std::errc{} && r.ptr == part.data() + part.size() &&
               value >= 0;
    };
    int w = 0;
    int h = 0;
    if (!number(a, w) || !number(b, h)) {
        error = "tamaño de ventana no válido en " + quoted +
                " (se escribe ancho x alto, p. ej. 1280x720)";
        return false;
    }
    if (w < kCopilotMinWidth || h < kCopilotMinHeight || w > kCopilotMaxWidth ||
        h > kCopilotMaxHeight) {
        error = "tamaño de ventana fuera de rango en " + quoted + " (de " +
                std::to_string(kCopilotMinWidth) + "x" + std::to_string(kCopilotMinHeight) + " a " +
                std::to_string(kCopilotMaxWidth) + "x" + std::to_string(kCopilotMaxHeight) + ")";
        return false;
    }
    width = w;
    height = h;
    return true;
}

} // namespace

namespace {

bool all_digits(std::string_view text) {
    if (text.empty()) {
        return false;
    }
    for (const char c : text) {
        if (c < '0' || c > '9') {
            return false;
        }
    }
    return true;
}

bool name_char(char c) {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-';
}

// Un nombre de equipo según la RFC 1123: etiquetas de 1 a 63 caracteres (letras, cifras y
// guiones, sin guion al principio ni al final) separadas por puntos, 253 en total. La última
// etiqueta no puede ser solo de cifras: gethostbyname de Windows lee «1234» o «100.101.102» como
// una IP abreviada y conectaría a otro sitio.
bool valid_host_name(std::string_view name) {
    if (name.empty() || name.size() > 253) {
        return false;
    }
    std::string_view last;
    std::size_t start = 0;
    while (start <= name.size()) {
        std::size_t end = name.find('.', start);
        if (end == std::string_view::npos) {
            end = name.size();
        }
        const std::string_view label = name.substr(start, end - start);
        if (label.empty() || label.size() > 63 || label.front() == '-' || label.back() == '-') {
            return false;
        }
        for (const char c : label) {
            if (!name_char(c)) {
                return false;
            }
        }
        last = label;
        start = end + 1;
    }
    return !all_digits(last);
}

} // namespace

bool parse_host_port(std::string_view text, std::string& address, std::uint16_t& port,
                     std::string& error) {
    const std::string quoted = "«" + std::string(text) + "»";
    if (std::count(text.begin(), text.end(), ':') > 1 || text.find('[') != std::string_view::npos) {
        error = "dirección no válida en " + quoted +
                " (las direcciones IPv6 no valen: usa la IPv4 que da tailscale ip -4)";
        return false;
    }
    std::string_view host = text;
    std::uint16_t parsed_port = port;
    const std::size_t colon = text.find(':');
    if (colon != std::string_view::npos) {
        host = text.substr(0, colon);
        const std::string_view port_text = text.substr(colon + 1);
        int value = 0;
        const std::from_chars_result r =
            std::from_chars(port_text.data(), port_text.data() + port_text.size(), value);
        if (port_text.empty() || r.ec != std::errc{} ||
            r.ptr != port_text.data() + port_text.size() || value < 1 || value > 65535) {
            error = "puerto no válido en " + quoted + " (de 1 a 65535)";
            return false;
        }
        parsed_port = static_cast<std::uint16_t>(value);
    }
    net::Ipv4 ip;
    if (!net::parse_ipv4(host, ip) && !valid_host_name(host)) {
        error = "dirección no válida en " + quoted +
                " (una IP como 100.101.102.103 o un nombre como pc-lucas, con el puerto "
                "opcional tras «:»)";
        return false;
    }
    address = std::string(host);
    port = parsed_port;
    return true;
}

bool parse_pad_arg(int argc, char** argv, int& pad, std::string& error) {
    pad = 0;
    bool given = false;
    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--mando") != 0) {
            continue;
        }
        if (given) {
            error = "--mando está repetido";
            return false;
        }
        given = true;
        const char* const text = i + 1 < argc ? argv[i + 1] : nullptr;
        int value = 0;
        std::from_chars_result r{};
        if (text != nullptr) {
            r = std::from_chars(text, text + std::strlen(text), value);
        }
        if (text == nullptr || text[0] == '\0' || r.ec != std::errc{} || *r.ptr != '\0' ||
            value < 1) {
            error = text == nullptr ? "--mando necesita un número (p. ej. --mando 2)"
                                    : "número de mando no válido en «" + std::string(text) +
                                          "» (un entero desde 1: la posición del mando)";
            return false;
        }
        pad = value;
        ++i;
    }
    return true;
}

bool parse_copilot_args(int argc, char** argv, CopilotArgs& out, std::string& error) {
    out = CopilotArgs{};
    if (!parse_pad_arg(argc, argv, out.pad, error)) {
        return false;
    }
    bool window_given = false;
    bool open_given = false;
    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--abierto") == 0) {
            if (open_given) {
                error = "--abierto está repetido";
                return false;
            }
            open_given = true;
            continue;
        }
        if (std::strcmp(argv[i], "--ventana") == 0) {
            if (window_given) {
                error = "--ventana está repetido";
                return false;
            }
            window_given = true;
            if (i + 1 >= argc || std::strncmp(argv[i + 1], "--", 2) == 0) {
                error = "--ventana necesita un tamaño (p. ej. --ventana 1280x720)";
                return false;
            }
            if (!parse_window_size(argv[++i], out.width, out.height, error)) {
                return false;
            }
            continue;
        }
        if (std::strcmp(argv[i], "--copiloto") != 0) {
            continue;
        }
        if (out.enabled) {
            error = "--copiloto está repetido";
            return false;
        }
        out.enabled = true;
        // El argumento siguiente es la dirección si no es otra opción.
        if (i + 1 >= argc || std::strncmp(argv[i + 1], "--", 2) == 0) {
            continue;
        }
        const std::string_view text = argv[++i];
        if (!parse_host_port(text, out.address, out.port, error)) {
            return false;
        }
    }
    if (open_given && out.enabled) {
        error = "--abierto es del juego que conduce (el host); no vale con --copiloto";
        return false;
    }
    out.open = open_given;
    if (window_given && !out.enabled) {
        error = "--ventana solo vale con --copiloto";
        return false;
    }
    return true;
}

} // namespace rally::platform
