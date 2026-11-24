#pragma once

// Rasteriza la silueta de los iconos de las marcas (platform/note_icons) a un tamaño en píxeles,
// con tres niveles (vacío, cuerpo y tinta) y sin el color del papel, para comprobar que dos iconos
// se distinguen por la forma y no por el color.

#include "platform/note_icons.h"
#include "png_dump.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

namespace rally::tests {

using Silhouette = std::vector<std::uint8_t>; // 0 vacío, 1 cuerpo, 2 tinta

inline int silhouette_side(double size_px) { return static_cast<int>(std::ceil(size_px)) + 2; }

inline Silhouette rasterize_icon(rally::game::NoteMark mark, double size_px) {
    const int n = silhouette_side(size_px);
    RgbImage img(n, n, {0, 0, 0});
    const auto vertex = [&](const std::array<float, 2>& v) {
        return ScreenVertex{0.5 * n + v[0] * size_px, 0.5 * n - v[1] * size_px, 1.0};
    };
    for (const auto role : {rally::platform::IconRole::Body, rally::platform::IconRole::Ink}) {
        for (const rally::platform::IconTri& t : rally::platform::mark_icon_tris(mark)) {
            if (t.role != role) {
                continue;
            }
            fill_triangle(img, vertex(t.a), vertex(t.b), vertex(t.c),
                          role == rally::platform::IconRole::Body
                              ? std::array<std::uint8_t, 3>{255, 0, 0}
                              : std::array<std::uint8_t, 3>{0, 0, 255});
        }
    }
    Silhouette out(static_cast<std::size_t>(n) * n, 0);
    for (std::size_t i = 0; i < out.size(); ++i) {
        out[i] = img.rgb[i * 3] != 0 ? 1 : (img.rgb[i * 3 + 2] != 0 ? 2 : 0);
    }
    return out;
}

struct SilhouetteReport {
    int min_diff = 1 << 30; // píxeles de diferencia de la pareja más parecida
    int mark_a = -1;
    int mark_b = -1;
};

inline SilhouetteReport compare_silhouettes(double size_px) {
    SilhouetteReport report;
    std::vector<Silhouette> all;
    for (int m = 0; m < rally::game::kNoteMarkCount; ++m) {
        all.push_back(rasterize_icon(static_cast<rally::game::NoteMark>(m), size_px));
    }
    for (int a = 0; a < rally::game::kNoteMarkCount; ++a) {
        for (int b = a + 1; b < rally::game::kNoteMarkCount; ++b) {
            int diff = 0;
            for (std::size_t i = 0; i < all[0].size(); ++i) {
                diff += all[static_cast<std::size_t>(a)][i] != all[static_cast<std::size_t>(b)][i];
            }
            if (diff < report.min_diff) {
                report = {diff, a, b};
            }
        }
    }
    return report;
}

} // namespace rally::tests
