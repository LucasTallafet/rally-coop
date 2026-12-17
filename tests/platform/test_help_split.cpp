// Pendientes del lote 10 (ayuda): la rama de help_grid que parte una sección más alta que la
// columna, y el título «Zona». Sin ventana.

#include "platform/keys.h"
#include "platform/screen_layout.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

using namespace rally::platform;

TEST_CASE("help_split: a section taller than the column splits and repeats its title") {
    const ScreenLayout layout = layout_screen(1280, 720);
    const auto table = help_table(ScreenKind::Game);
    // Altura forzada: 8 filas con la del título, 7 por columna; la sección Conducir tiene más.
    constexpr int kMaxRows = 8;
    constexpr int kCapacity = kMaxRows - 1;
    const HelpGrid grid = help_grid(table, layout.m, kMaxRows, 100000);
    REQUIRE_FALSE(grid.cells.empty());
    CHECK(grid.rows <= kMaxRows);
    std::map<std::pair<int, int>, std::vector<HelpCell>> columns;
    std::map<int, int> titles;
    std::map<int, int> entries;
    std::set<int> seen;
    for (const HelpCell& cell : grid.cells) {
        columns[{cell.page, cell.column}].push_back(cell);
        if (cell.binding < 0) {
            ++titles[static_cast<int>(cell.block)];
        } else {
            ++entries[static_cast<int>(cell.block)];
            CHECK(seen.insert(cell.binding).second); // ninguna entrada se repite
        }
    }
    CHECK(seen.size() == table.size()); // ninguna se pierde
    bool split_found = false;
    for (const auto& [block, count] : entries) {
        INFO("bloque ", block);
        if (count + 1 > kCapacity) {
            split_found = true;
            // Cada columna lleva su título y kCapacity - 1 entradas como mucho.
            const int per_column = kCapacity - 1;
            CHECK(titles[block] >= 2);
            CHECK(titles[block] >= (count + per_column - 1) / per_column);
        } else {
            CHECK(titles[block] == 1);
        }
    }
    CHECK(split_found); // si no, el caso no mide la rama de partir
    for (auto& [where, cells] : columns) {
        std::sort(cells.begin(), cells.end(),
                  [](const HelpCell& a, const HelpCell& b) { return a.row < b.row; });
        INFO("página ", where.first, " columna ", where.second);
        CHECK(cells[0].row == 1);
        CHECK(cells[0].binding < 0); // toda columna empieza con un título
        CHECK(cells.back().row < kMaxRows);
        CHECK(cells.back().binding >= 0); // un título nunca queda solo al final
        for (std::size_t i = 1; i < cells.size(); ++i) {
            CHECK(cells[i].row == cells[i - 1].row + 1);
        }
    }
    // La columna que continúa Conducir repite su título: la primera celda es de Conducir y es
    // título en cada columna donde aparecen entradas de Conducir al principio.
    int drive_columns = 0;
    for (const auto& [where, cells] : columns) {
        if (cells[0].block == KeyBlock::Drive) {
            ++drive_columns;
        }
    }
    CHECK(drive_columns >= 2);
}

TEST_CASE("help_split: the Zona title is a title cell, drawn as the others") {
    // Los dibujos pintan en amarillo toda celda sin entrada (binding < 0): «Zona» lo es.
    const ScreenLayout layout = layout_screen(1280, 720);
    const auto table = help_table(ScreenKind::Game);
    const UiRect help = layout.rect(Layer::Help);
    const HelpGrid grid = help_grid(table, layout.m, help.h / layout.m.line, help.w);
    int zone_titles = 0;
    for (const HelpCell& cell : grid.cells) {
        if (cell.block == KeyBlock::Zone && cell.binding < 0) {
            ++zone_titles;
        }
    }
    CHECK(zone_titles >= 1);
    CHECK(std::string(key_block_name(KeyBlock::Zone)) == "Zona");
}
