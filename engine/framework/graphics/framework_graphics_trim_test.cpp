#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include "trim_bake.hpp"
#include "trim_read.hpp"

using namespace framework::graphics;

namespace {

int failures = 0;
int cases = 0;

void check(bool ok, const std::string& what) {
    ++cases;
    if (ok) return;
    std::printf("  FAIL: %s\n", what.c_str());
    ++failures;
}

struct Picture {
    uint32_t w = 0, h = 0;
    std::vector<uint8_t> rgba;
    Picture(uint32_t width, uint32_t height) : w(width), h(height), rgba(std::size_t{width} * height * 4) {}
    void set(uint32_t x, uint32_t y, uint8_t alpha = 255) { rgba[(std::size_t{y} * w + x) * 4 + 3] = alpha; }
    bool seen(uint32_t x, uint32_t y) const { return rgba[(std::size_t{y} * w + x) * 4 + 3] != 0; }
    TrimImage image() const { return {rgba, w, h}; }
    TrimCell whole() const { return {0, 0, w, h}; }
};

struct Rng {
    uint32_t state;
    uint32_t next(uint32_t below) {
        state = state * 1664525u + 1013904223u;
        return (state >> 16) % below;
    }
};

int64_t side(const TrimPoint& a, const TrimPoint& b, int64_t x, int64_t y) {
    return (int64_t{b.x} - a.x) * (y - 2 * int64_t{a.y}) - (int64_t{b.y} - a.y) * (x - 2 * int64_t{a.x});
}

int covers(const TrimRow& row, int64_t x, int64_t y) {
    int hits = 0;
    for (uint32_t i = 0; i + 2 < TRIM_POINTS; ++i) {
        const TrimPoint &a = row.points[i], &b = row.points[i + 1], &c = row.points[i + 2];
        const int64_t d[3] = {side(a, b, x, y), side(b, c, x, y), side(c, a, x, y)};
        const bool flat = side(a, b, 2 * int64_t{c.x}, 2 * int64_t{c.y}) == 0;
        if (!flat && (std::ranges::all_of(d, [](int64_t v) { return v >= 0; }) ||
                      std::ranges::all_of(d, [](int64_t v) { return v <= 0; })))
            ++hits;
    }
    return hits;
}

bool shows_all(const Picture& p, const TrimRow& row) {
    for (int64_t y = 0; y < row.h; ++y)
        for (int64_t x = 0; x < row.w; ++x) {
            if (!p.seen(static_cast<uint32_t>(row.x + x), static_cast<uint32_t>(row.y + y))) continue;
            for (int64_t v = 8 * y - 2; v <= 8 * y + 10; v += 2)
                for (int64_t u = 8 * x - 2; u <= 8 * x + 10; u += 2) {
                    if (u < 0 || v < 0 || u > 8 * int64_t{row.w} || v > 8 * int64_t{row.h}) continue;
                    if (covers(row, u, v) == 0) return false;
                }
        }
    return true;
}

bool in_order(const TrimRow& row) {
    const auto level = [&](auto along, auto across) {
        for (uint32_t i = 0; i < TRIM_POINTS; i += 2) {
            const TrimPoint &a = row.points[i], &b = row.points[i + 1];
            if (along(a) != along(b) || across(a) > across(b)) return false;
            if (i > 0 && along(row.points[i - 1]) > along(a)) return false;
        }
        return true;
    };
    const auto x = [](const TrimPoint& p) { return p.x; };
    const auto y = [](const TrimPoint& p) { return p.y; };
    return level(y, x) || level(x, y);
}

void random_pictures() {
    Rng rng{7};
    const int before = failures;
    for (uint32_t round = 0; round < 400; ++round) {
        Picture p(1 + rng.next(40), 1 + rng.next(40));
        const uint32_t blobs = 1 + rng.next(4);
        for (uint32_t b = 0; b < blobs; ++b) {
            const uint32_t cx = rng.next(p.w), cy = rng.next(p.h), r = rng.next(12);
            for (uint32_t y = 0; y < p.h; ++y)
                for (uint32_t x = 0; x < p.w; ++x) {
                    const uint32_t dx = x > cx ? x - cx : cx - x, dy = y > cy ? y - cy : cy - y;
                    if (round % 2 == 0 ? dx + dy <= r : dx * dx + dy * dy <= r * r) p.set(x, y, 1);
                }
        }
        TrimRow row;
        TrimCount count;
        const bool saves = trim_cell(p.image(), p.whole(), row, count);
        const std::string at = "picture " + std::to_string(round);
        if (!shows_all(p, row)) check(false, at + ": the mesh hides a visible texel");
        if (!in_order(row) || !trim_row_ok(row)) check(false, at + ": the strip folds over itself or leaves the cell");
        if (count.seen > count.mesh || count.mesh > count.cell || (!saves && count.mesh != count.cell))
            check(false, at + ": the counts disagree");
    }
    check(failures == before, "400 random pictures");
}

Picture diamond() {
    Picture p(32, 32);
    for (int y = 0; y < 32; ++y)
        for (int x = 0; x < 32; ++x)
            if (std::abs(2 * x - 31) + std::abs(2 * y - 31) <= 31) p.set(static_cast<uint32_t>(x), static_cast<uint32_t>(y));
    return p;
}

void counts() {
    TrimRow row;
    TrimCount count;
    const Picture d = diamond();
    check(trim_cell(d.image(), d.whole(), row, count), "a diamond is worth a mesh");
    std::printf("  diamond: cell %llu, seen %llu, mesh %llu\n", static_cast<unsigned long long>(count.cell),
                static_cast<unsigned long long>(count.seen), static_cast<unsigned long long>(count.mesh));
    check(count.cell == 1024 && count.seen == 480 && count.mesh == 537, "a mesh of a diamond stays close to it");
    Picture full(5, 3);
    for (uint32_t i = 0; i < 15; ++i) full.set(i % 5, i / 5);
    check(!trim_cell(full.image(), full.whole(), row, count) && count.mesh == 15, "a full cell keeps its rectangle");
    const Picture empty(5, 3);
    check(trim_cell(empty.image(), empty.whole(), row, count) && count.mesh == 0 && count.seen == 0,
          "an empty cell draws nothing");
    Picture dot(16, 16);
    dot.set(9, 4, 1);
    check(trim_cell(dot.image(), dot.whole(), row, count) && trim_double_area(row) == 2 * 6 * 6,
          "one texel keeps a quarter of a texel around");
    check(trim_cell(dot.image(), {8, 4, 8, 8}, row, count) && row.x == 8 && row.y == 4 && count.seen == 1 &&
              row.points[0].x == 3 && row.points[0].y == 0,
          "points are counted from the corner of the cell");
    check(trim_cell(dot.image(), {0, 0, 8, 8}, row, count) && count.seen == 0, "a neighbour cell is not looked at");
    Picture wide(64, 9), tall(9, 64);
    for (uint32_t i = 0; i < 64; ++i) {
        wide.set(i, i % 2 == 0 ? 4 : i / 8);
        tall.set(i % 2 == 0 ? 4 : i / 8, i);
    }
    TrimCount turned;
    TrimRow other;
    trim_cell(wide.image(), wide.whole(), row, count);
    trim_cell(tall.image(), tall.whole(), other, turned);
    check(count.mesh == turned.mesh && count.mesh < count.cell, "columns serve a wide picture as rows serve a tall one");
}

void refusals() {
    const Picture p(8, 8);
    TrimRow row;
    TrimCount count;
    for (const TrimCell& c : {TrimCell{0, 0, 0, 4}, {0, 0, 4, 0}, {1, 0, 8, 8}, {0, 1, 8, 8}, {9, 0, 1, 1}})
        check(!trim_cell(p.image(), c, row, count) && count.cell == 0, "a cell past the picture is refused");
    check(!trim_cell({p.rgba, 8, 9}, {0, 0, 8, 8}, row, count), "a picture of another size is refused");
    std::vector<uint8_t> out;
    std::string error;
    check(!bake_trims({}, out, error) && out.empty() && !error.empty(), "an empty section is refused");
    const std::vector<TrimRow> many(std::size_t{MAX_TRIMS} + 1, TrimRow{1, 0, 0, 1, 1, {}});
    check(!bake_trims(many, out, error) && error == "cannot bake 65536 trim meshes; allowed 1 to 65535, each inside its cell",
          error);
    check(bake_trims(std::span(many).first(MAX_TRIMS), out, error), "65535 meshes fit");
}

} // namespace

int main() {
    random_pictures();
    counts();
    refusals();
    std::printf("graphics-trim: %s - %d cases\n", failures == 0 ? "PASS" : "FAIL", cases);
    return failures == 0 ? 0 : 1;
}
