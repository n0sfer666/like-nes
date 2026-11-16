#include <cstdio>
#include <optional>
#include <string>
#include <vector>

#include "map_bake.hpp"
#include "map_read.hpp"

namespace {

int fails = 0;

void check(bool ok, const char* what) {
    if (!ok) {
        std::printf("  FAIL: %s\n", what);
        ++fails;
    }
}

using namespace framework::tilemap;

const std::string SOURCE =
    "map | tiny\n"
    "tile_size | 16\n"
    "origin | 8 | -16\n"
    "legend | . | empty\n"
    "legend | X | solid\n"
    "legend | L | tag=ladder\n"
    "row | X.L\n"
    "row | .XX\n";

// Число расхождений ограничивает лог при ошибке в каждом тайле и оставляет координаты сбоя.
int diff(const TileGrid& grid, const ParsedMap& want, bool loud) {
    if (grid.width() != want.width || grid.height() != want.height) {
        if (loud) std::printf("  FAIL: map '%s': baked %ux%u, source %ux%u\n", want.name.c_str(),
                              grid.width(), grid.height(), want.width, want.height);
        return 1;
    }
    int count = 0;
    for (uint32_t y = 0; y < want.height; ++y) {
        for (uint32_t x = 0; x < want.width; ++x) {
            const TileFlags expected = want.flags[static_cast<std::size_t>(y) * want.width + x];
            const TileFlags actual = grid.at(static_cast<int32_t>(x), static_cast<int32_t>(y));
            if (actual == expected) continue;
            ++count;
            if (loud && count <= 10)
                std::printf("  FAIL: map '%s' tile %u,%u: baked %u, source %u\n", want.name.c_str(),
                            x, y, actual, expected);
        }
    }
    return count;
}

} // namespace

int main() {
    std::printf("tilemap section bake/read round-trip\n");
    std::vector<ParsedMap> want;
    MapBakeError error;
    check(parse_maps(SOURCE, want, error), "small map source parses");
    if (fails != 0) {
        std::printf("framework-tilemap-bundle: FAIL\n");
        return 1;
    }

    std::vector<uint8_t> bytes;
    check(bake_maps(SOURCE, bytes, error), "small map source bakes");
    TileMapTable table;
    check(table.open(bytes.data(), bytes.size()), "baked section opens as a map table");
    if (!table.valid()) {
        std::printf("framework-tilemap-bundle: FAIL\n");
        return 1;
    }
    check(table.count() == want.size(), "every source map is present");

    for (const ParsedMap& expected : want) {
        const std::optional<TileGrid> grid = table.find(expected.name.c_str());
        check(grid.has_value(), "a map resolves by name");
        if (!grid) continue;
        check(grid->tile_size() == expected.tile_size, "the table keeps the source tile size");
        check(grid->origin() == expected.origin, "the table keeps the source origin");
        check(diff(*grid, expected, true) == 0, "the table agrees with every source tile");
    }

    // Позитивный контроль сверки не даёт молча пропустить отключённое сравнение раскладки.
    if (!want.empty()) {
        const std::optional<TileGrid> grid = table.find(want[0].name.c_str());
        ParsedMap broken = want[0];
        broken.flags[0] = static_cast<TileFlags>(broken.flags[0] ^ TILE_SOLID);
        check(grid && diff(*grid, broken, false) == 1, "the comparison detects a changed tile");
    }

    std::printf("framework-tilemap-bundle: %s\n", fails == 0 ? "PASS" : "FAIL");
    return fails == 0 ? 0 : 1;
}
