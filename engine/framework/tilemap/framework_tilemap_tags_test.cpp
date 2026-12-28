#include <algorithm>
#include <cstdio>
#include <optional>
#include <vector>

#include "map_bake.hpp"
#include "map_read.hpp"
#include "platform_args.hpp"
#include "tilemap_query.hpp"

namespace {

using namespace framework;
using namespace framework::tilemap;

int fails = 0;

void check(bool ok, const char* what) {
    if (!ok) {
        std::printf("  FAIL: %s\n", what);
        ++fails;
    }
}

constexpr char SOURCE[] =
    "map | field\ntile_size | 16\norigin | 0 | 0\n"
    "legend | . | empty\n"
    "legend | T | tag=route | tag=Route\n"
    "legend | X | solid | tag=route\n"
    "legend | P | solid | oneway | tag=route\n"
    "legend | S | solid | slope_br | tag=route\n"
    "row | ....\nrow | TXPS\n";

std::optional<TileGrid> load_grid() {
    std::vector<uint8_t> bytes;
    MapBakeError error;
    TileMapTable table;
    if (!bake_maps(SOURCE, bytes, error) || !table.open(bytes.data(), bytes.size())) return {};
    return table.find("field");
}

fix32 fx(int v) { return fix32::from_int(v); }

bool falls_through(const TileGrid& grid, int column) {
    const physics::Shape mover = physics::sanitize(physics::box(fx(3), fx(3)));
    TileHit hit;
    return !shapecast(grid, mover, {fx(8 + 16 * column), fx(4)}, fix32{},
                     {fix32{}, fx(28)}, TileFilter{}, hit);
}

void test_grid(const TileGrid& grid) {
    check(grid.tag_count(0, 1) == 2, "both names survive after the section storage goes away");
    check(grid.tag_at(0, 1, 0) == "Route" && grid.tag_at(0, 1, 1) == "route",
          "names enumerate in canonical order");
    check(grid.has_tag(0, 1, "Route") && grid.has_tag(0, 1, "route") &&
              !grid.has_tag(0, 1, "ROUTE"),
          "lookup is case-sensitive");
    check(grid.tag_at(0, 1, 2).empty() && grid.tag_count(-1, 1) == 0 &&
              !grid.has_tag(4, 1, "route") && !grid.has_tag(0, 0, "route"),
          "missing indices, tiles and tags return empty results");
    for (int x = 0; x < 4; ++x) check(grid.has_tag(x, 1, "route"), "each tagged tile retains its name");
    check(falls_through(grid, 0), "tag-only tile has no collision");
    check(!falls_through(grid, 1), "tagged solid still collides");
    check(!falls_through(grid, 2), "tagged one-way still holds from above");
    check(!falls_through(grid, 3), "tagged slope still collides");

    const physics::Shape mover = physics::sanitize(physics::box(fx(3), fx(3)));
    TileHit hit;
    check(!shapecast(grid, mover, {fx(40), fx(40)}, fix32{}, {fix32{}, fx(-28)}, TileFilter{}, hit),
          "tagged one-way stays open from below");
}

void test_bake_tags() {
    std::vector<ParsedMap> maps;
    MapBakeError error;
    check(parse_maps(SOURCE, maps, error), "the map parses before programmatic editing");
    if (maps.empty()) return;
    auto& indices = maps.front().tags["route"];
    check(indices.size() == 4, "the source shares a name among four cells");
    if (indices.empty()) return;
    std::vector<uint8_t> canonical;
    check(bake_maps(maps, canonical, error), "programmatic map bakes");
    std::reverse(indices.begin(), indices.end());
    std::vector<uint8_t> reordered;
    check(bake_maps(maps, reordered, error) && canonical == reordered,
          "reordering indices does not change the bytes");
    indices.push_back(indices.front());
    check(!bake_maps(maps, reordered, error), "programmatic duplicate tag on a tile is refused");
    indices.back() = maps.front().width * maps.front().height;
    check(!bake_maps(maps, reordered, error), "programmatic tag outside the grid is refused");
}

} // namespace

int main(int argc, char** argv) {
    platform::Args utf8_argv(argc, argv);
    const auto grid = load_grid();
    check(grid.has_value(), "tilemap with tags bakes and loads");
    if (grid) test_grid(*grid);
    test_bake_tags();
    std::printf("framework-tilemap-tags: %s\n", fails == 0 ? "PASS" : "FAIL");
    return fails == 0 ? 0 : 1;
}
