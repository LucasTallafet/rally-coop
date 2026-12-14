#include "platform/profile_banner.h"

#include "platform/ui_text.h"

namespace rally::platform {

std::vector<std::string> wrap_text(std::string_view text, int font_size, int max_width,
                                   int max_lines) {
    std::vector<std::string> lines;
    while (!text.empty() && text.front() == ' ') {
        text.remove_prefix(1);
    }
    while (!text.empty() && static_cast<int>(lines.size()) < max_lines) {
        bool ellipsis = false;
        const std::size_t fit = fit_text(text, font_size, max_width, ellipsis);
        const bool last = static_cast<int>(lines.size()) + 1 == max_lines;
        if (!ellipsis) {
            lines.emplace_back(text);
            return lines;
        }
        if (last) {
            // fit_text ya cuenta los puntos suspensivos dentro del ancho.
            lines.push_back(std::string(text.substr(0, fit)) + "...");
            return lines;
        }
        // Los bytes que caben, hasta el último espacio.
        std::size_t cut = text.substr(0, fit).find_last_of(' ');
        std::size_t next = 0;
        if (cut == std::string_view::npos || cut == 0) {
            cut = fit == 0 ? 1 : fit; // una palabra que no cabe: se parte
            next = cut;
        } else {
            next = cut + 1;
        }
        lines.emplace_back(text.substr(0, cut));
        text.remove_prefix(next);
        while (!text.empty() && text.front() == ' ') {
            text.remove_prefix(1);
        }
    }
    return lines;
}

} // namespace rally::platform
