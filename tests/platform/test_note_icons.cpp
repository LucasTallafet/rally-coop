// Los iconos de las marcas de una nota (lote 8, diales-2): una sola geometría pura para el panel y
// las ruedas. Todos antihorarios, cada uno con su forma, dentro de la caja unidad. Sin ventana.

#include "icon_raster.h"
#include "platform/copilot_dials.h"
#include "platform/note_icons.h"

#include <doctest/doctest.h>

using namespace rally;
using namespace rally::platform;

TEST_CASE("note icons: every mark has icon triangles, all counter-clockwise and in the unit box") {
    for (int m = 0; m < game::kNoteMarkCount; ++m) {
        const auto mark = static_cast<game::NoteMark>(m);
        const auto tris = mark_icon_tris(mark);
        INFO("marca ", m);
        REQUIRE_FALSE(tris.empty());
        bool has_body = false;
        for (const IconTri& t : tris) {
            CHECK(icon_signed_area(t) > 0.0f);
            has_body = has_body || t.role == IconRole::Body;
            for (const auto* v : {&t.a, &t.b, &t.c}) {
                CHECK(std::abs((*v)[0]) <= 0.5f + 1e-4f);
                CHECK(std::abs((*v)[1]) <= 0.5f + 1e-4f);
            }
        }
        CHECK(has_body);
    }
}

TEST_CASE("note icons: no two of the 11 marks have the same silhouette, at several sizes") {
    for (const double size : {9.0, 12.0, 16.0, 23.0, 40.0}) {
        const tests::SilhouetteReport r = tests::compare_silhouettes(size);
        MESSAGE("icono de ", size, " px: la pareja más parecida es ", r.mark_a, " y ", r.mark_b,
                ", con ", r.min_diff, " px de diferencia");
        CHECK(r.min_diff >= 1);
    }
}

TEST_CASE("note icons: the 8 hazards have an icon of their own") {
    int hazards = 0;
    for (int m = 0; m < game::kNoteMarkCount; ++m) {
        const auto mark = static_cast<game::NoteMark>(m);
        if (game::is_hazard(mark)) {
            ++hazards;
            CHECK_FALSE(mark_icon_tris(mark).empty());
        }
    }
    CHECK(hazards == kHazardCount);
}

TEST_CASE("counter label: 0 is y, anything else is metres") {
    CHECK(distance_label(0) == "y");
    CHECK(distance_label(10) == "10 m");
    CHECK(distance_label(990) == "990 m");
    CHECK(game::distance_text(game::counter_distance(0)) == "y");
}
