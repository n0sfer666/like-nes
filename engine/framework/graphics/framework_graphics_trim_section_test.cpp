#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "hash_mix.hpp"
#include "section_format.hpp"
#include "trim_bake.hpp"
#include "trim_read.hpp"

using namespace framework::graphics;

namespace {

constexpr uint64_t GOLDEN = 0x69412c9b98b307d4;
constexpr uint32_t SIDE = 32;

int failures = 0;
int cases = 0;

void check(bool ok, const std::string& what) {
    ++cases;
    if (ok) return;
    std::printf("  FAIL: %s\n", what.c_str());
    ++failures;
}

std::vector<uint8_t> triangle() {
    std::vector<uint8_t> rgba(std::size_t{SIDE} * SIDE * 4);
    for (uint32_t y = 0; y < SIDE; ++y)
        for (uint32_t x = 0; x <= y; ++x) rgba[(std::size_t{y} * SIDE + x) * 4 + 3] = 255;
    return rgba;
}

void section() {
    const std::vector<uint8_t> texels = triangle();
    const TrimImage image{texels, SIDE, SIDE};
    std::vector<TrimRow> rows(3);
    TrimCount count;
    check(trim_cell(image, {0, 0, 32, 32}, rows[0], count) && trim_cell(image, {0, 0, 16, 16}, rows[1], count) &&
              trim_cell(image, {16, 0, 16, 32}, rows[2], count),
          "three cells of one picture");
    for (TrimRow& r : rows) r.texture_guid = 42;
    std::vector<uint8_t> good;
    std::string error;
    if (!bake_trims(rows, good, error)) return check(false, error);
    uint64_t hash = framework::physics::FNV_OFFSET;
    framework::physics::mix_bytes(hash, good.data(), good.size());
    std::printf("  trims section: %zu bytes, hash = 0x%016llx\n", good.size(), static_cast<unsigned long long>(hash));
    check(hash == GOLDEN, "golden hash of the trims section");
    TrimTable t;
    check(t.open(good.data(), good.size()) && t.rows().size() == 3, "the section opens");
    check(t.whole(42, 32, 32) == 1 && t.find(42, 16, 0, 16, 32) == 3, "a cell is found by its number from one");
    check(t.whole(43, 32, 32) == NO_TRIM && t.find(42, 16, 0, 16, 31) == NO_TRIM, "a stranger has no mesh");
    for (std::size_t size = 0; size < good.size(); ++size)
        if (t.open(good.data(), size)) check(false, "a section cut to " + std::to_string(size) + " bytes opens");
    const auto broken = [&](const std::string& what, auto change) {
        std::vector<uint8_t> bytes = good;
        const std::size_t at = sizeof(framework::core::SectionHeader) + 2 * sizeof(TrimRow);
        TrimRow r;
        std::memcpy(&r, bytes.data() + at, sizeof(r));
        change(r);
        std::memcpy(bytes.data() + at, &r, sizeof(r));
        check(!t.open(bytes.data(), bytes.size()) && t.rows().empty(), what);
    };
    broken("a point right of the cell opens", [](TrimRow& r) { r.points[15].x = 16 * TRIM_TEXEL + 1; });
    broken("a point below the cell opens", [](TrimRow& r) { r.points[15].y = 32 * TRIM_TEXEL + 1; });
    broken("a cell without width opens", [](TrimRow& r) { r = TrimRow{42, 0, 0, 0, 8, {}}; });
    broken("a cell without height opens", [](TrimRow& r) { r = TrimRow{42, 0, 0, 8, 0, {}}; });
    broken("a cell past the side limit opens", [](TrimRow& r) { r.w = MAX_TRIM_SIDE + 1; });
}

} // namespace

int main() {
    section();
    std::printf("graphics-trim-section: %s - %d cases\n", failures == 0 ? "PASS" : "FAIL", cases);
    return failures == 0 ? 0 : 1;
}
