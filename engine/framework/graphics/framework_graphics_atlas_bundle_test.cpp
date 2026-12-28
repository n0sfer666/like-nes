#include <cstdio>
#include <optional>
#include <string>
#include <vector>

#include "atlas_bake.hpp"
#include "atlas_read.hpp"

namespace {

int fails = 0;

void check(bool ok, const char* what) {
    if (!ok) {
        std::printf("  FAIL: %s\n", what);
        ++fails;
    }
}

using namespace framework::graphics;

const std::string SOURCE =
    "atlas | 32 | 16\n"
    "region | first | 0 | 0 | 8 | 8 | 4 | 8\n"
    "region | second | 16 | 4 | 8 | 8 | 2 | 6\n";

// Число расхождений по полям показывает, что именно не доехало от исходника к читателю.
int diff(const AtlasRegion& got, const ParsedRegion& want, bool loud) {
    int count = 0;
    const struct {
        const char* name;
        int32_t got;
        int32_t want;
    } fields[] = {
        {"x", got.x, want.x}, {"y", got.y, want.y}, {"w", got.w, want.w}, {"h", got.h, want.h},
        {"pivot.x", got.pivot.x.raw, want.pivot.x.raw}, {"pivot.y", got.pivot.y.raw, want.pivot.y.raw},
    };
    for (const auto& field : fields) {
        if (field.got == field.want) continue;
        ++count;
        if (loud) std::printf("  FAIL: region '%s' %s: baked %d, source %d\n", want.name.c_str(),
                              field.name, field.got, field.want);
    }
    return count;
}

} // namespace

int main() {
    std::printf("atlas section bake/read round-trip\n");
    ParsedAtlas want;
    AtlasBakeError error;
    check(parse_atlas(SOURCE, want, error), "small atlas source parses");
    if (fails != 0) {
        std::printf("framework-graphics-atlas-bundle: FAIL\n");
        return 1;
    }

    std::vector<uint8_t> bytes;
    check(bake_atlas(SOURCE, bytes, error), "small atlas source bakes");
    AtlasTable table;
    check(table.open(bytes.data(), bytes.size()), "baked section opens as an atlas table");
    if (!table.valid()) {
        std::printf("framework-graphics-atlas-bundle: FAIL\n");
        return 1;
    }
    check(table.count() == want.regions.size(), "every source region is present");
    check(table.page_width() == want.page_width && table.page_height() == want.page_height,
          "the table keeps the source page size");

    for (std::size_t i = 0; i < want.regions.size(); ++i) {
        const ParsedRegion& expected = want.regions[i];
        const std::optional<RegionId> id = table.find(expected.name.c_str());
        check(id.has_value(), "a region resolves by name");
        if (!id) continue;
        check(*id == i, "a name resolves to declaration order");
        const std::optional<AtlasRegion> actual = table.region(*id);
        check(actual.has_value(), "a region reads back from the table");
        if (actual) check(diff(*actual, expected, true) == 0, "the table agrees with the source fields");
    }

    // Позитивный контроль сверки не даёт молча пропустить отключённое сравнение.
    if (!want.regions.empty()) {
        const std::optional<RegionId> id = table.find(want.regions[0].name.c_str());
        ParsedRegion broken = want.regions[0];
        broken.pivot.y = fix32::from_raw(broken.pivot.y.raw + 1);
        const std::optional<AtlasRegion> actual = id ? table.region(*id) : std::nullopt;
        check(actual && diff(*actual, broken, false) == 1, "the comparison detects a changed pivot");
    }

    std::printf("framework-graphics-atlas-bundle: %s\n", fails == 0 ? "PASS" : "FAIL");
    return fails == 0 ? 0 : 1;
}
