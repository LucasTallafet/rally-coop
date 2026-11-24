#include "platform/note_icons.h"

#include <cmath>
#include <vector>

namespace rally::platform {

namespace {

using P = std::array<float, 2>;
constexpr float kPi = 3.14159265358979323846f;

struct Builder {
    std::vector<IconTri> tris;

    // Siempre antihorario: si el área sale negativa se intercambian dos vértices.
    void tri(P a, P b, P c, IconRole role = IconRole::Body) {
        IconTri t{a, b, c, role};
        if (icon_signed_area(t) < 0.0f) {
            t.b = c;
            t.c = b;
        }
        tris.push_back(t);
    }
    void quad(P a, P b, P c, P d, IconRole role = IconRole::Body) {
        tri(a, b, c, role);
        tri(a, c, d, role);
    }
    // Polígono convexo o en forma de estrella respecto a `center`: abanico.
    void fan(P center, const std::vector<P>& ring) {
        for (std::size_t i = 0; i < ring.size(); ++i) {
            tri(center, ring[i], ring[(i + 1) % ring.size()]);
        }
    }
};

Builder build(game::NoteMark mark) {
    Builder b;
    switch (mark) {
    case game::NoteMark::Tightens: // ▶◀
        b.tri({-0.5f, -0.35f}, {-0.5f, 0.35f}, {-0.04f, 0.0f});
        b.tri({0.5f, -0.35f}, {0.04f, 0.0f}, {0.5f, 0.35f});
        break;
    case game::NoteMark::Opens: // ◀▶
        b.tri({-0.04f, -0.35f}, {-0.04f, 0.35f}, {-0.5f, 0.0f});
        b.tri({0.04f, -0.35f}, {0.5f, 0.0f}, {0.04f, 0.35f});
        break;
    case game::NoteMark::Long: // barra con dos topes
        b.quad({-0.5f, -0.1f}, {0.5f, -0.1f}, {0.5f, 0.1f}, {-0.5f, 0.1f});
        b.quad({-0.5f, -0.35f}, {-0.38f, -0.35f}, {-0.38f, 0.35f}, {-0.5f, 0.35f});
        b.quad({0.38f, -0.35f}, {0.5f, -0.35f}, {0.5f, 0.35f}, {0.38f, 0.35f});
        break;
    case game::NoteMark::DontCut: // X
        b.quad({-0.5f, -0.38f}, {-0.34f, -0.5f}, {0.5f, 0.38f}, {0.34f, 0.5f});
        b.quad({-0.5f, 0.38f}, {-0.34f, 0.5f}, {0.5f, -0.38f}, {0.34f, -0.5f});
        break;
    case game::NoteMark::Crest: { // bulto: medio disco sobre una base
        constexpr int kFan = 8;
        for (int i = 0; i < kFan; ++i) {
            const float a0 = kPi * static_cast<float>(i) / kFan;
            const float a1 = kPi * static_cast<float>(i + 1) / kFan;
            b.tri({0.0f, -0.35f}, {0.5f * std::cos(a0), -0.35f + 0.8f * std::sin(a0)},
                  {0.5f * std::cos(a1), -0.35f + 0.8f * std::sin(a1)});
        }
        break;
    }
    case game::NoteMark::Jump: // rampa y un salto
        b.tri({-0.5f, -0.4f}, {0.12f, -0.4f}, {0.12f, 0.05f});
        b.quad({0.22f, 0.12f}, {0.5f, 0.12f}, {0.5f, 0.4f}, {0.22f, 0.4f});
        break;
    case game::NoteMark::Caution: // triángulo con «!»
        b.tri({-0.5f, -0.42f}, {0.5f, -0.42f}, {0.0f, 0.5f});
        b.quad({-0.06f, -0.08f}, {0.06f, -0.08f}, {0.06f, 0.24f}, {-0.06f, 0.24f}, IconRole::Ink);
        b.quad({-0.06f, -0.3f}, {0.06f, -0.3f}, {0.06f, -0.17f}, {-0.06f, -0.17f}, IconRole::Ink);
        break;
    case game::NoteMark::Bumps: // baches: tres dientes seguidos
        for (int i = 0; i < 3; ++i) {
            const float x0 = -0.5f + 0.34f * static_cast<float>(i);
            b.tri({x0, -0.3f}, {x0 + 0.32f, -0.3f}, {x0 + 0.16f, 0.3f});
        }
        break;
    case game::NoteMark::Rocks: // piedras: una grande y una pequeña, de aristas
        b.fan({-0.14f, -0.08f}, {{-0.5f, -0.4f},
                                 {-0.42f, 0.1f},
                                 {-0.12f, 0.42f},
                                 {0.18f, 0.2f},
                                 {0.22f, -0.3f},
                                 {-0.1f, -0.45f}});
        b.fan({0.34f, -0.3f}, {{0.24f, -0.46f}, {0.28f, -0.14f}, {0.46f, -0.08f}, {0.5f, -0.44f}});
        break;
    case game::NoteMark::Narrows: // se estrecha: dos bordes que convergen hacia arriba
        b.quad({-0.5f, -0.5f}, {-0.34f, -0.5f}, {-0.04f, 0.5f}, {-0.2f, 0.5f});
        b.quad({0.34f, -0.5f}, {0.5f, -0.5f}, {0.2f, 0.5f}, {0.04f, 0.5f});
        break;
    case game::NoteMark::AdverseCamber: // contraperalte: calzada inclinada y algo que resbala
        b.quad({-0.5f, 0.12f}, {0.5f, -0.3f}, {0.5f, -0.14f}, {-0.5f, 0.28f});
        b.quad({0.12f, -0.1f}, {0.42f, -0.22f}, {0.42f, 0.08f}, {0.12f, 0.2f});
        break;
    }
    return b;
}

struct IconSet {
    std::array<std::vector<IconTri>, game::kNoteMarkCount> icons;
    IconSet() {
        for (int m = 0; m < game::kNoteMarkCount; ++m) {
            icons[static_cast<std::size_t>(m)] = build(static_cast<game::NoteMark>(m)).tris;
        }
    }
};

} // namespace

float icon_signed_area(const IconTri& t) {
    return 0.5f * ((t.b[0] - t.a[0]) * (t.c[1] - t.a[1]) - (t.c[0] - t.a[0]) * (t.b[1] - t.a[1]));
}

std::span<const IconTri> mark_icon_tris(game::NoteMark mark) {
    static const IconSet set;
    return set.icons[static_cast<std::size_t>(mark)];
}

} // namespace rally::platform
