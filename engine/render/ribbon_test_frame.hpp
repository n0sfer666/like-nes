#pragma once

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <limits>
#include <span>
#include <vector>

#include "field_make.hpp"
#include "ribbon_list.hpp"

namespace render::ribbon_test {

inline constexpr float NONE = std::numeric_limits<float>::quiet_NaN();
inline constexpr float ENDLESS = std::numeric_limits<float>::infinity();
inline constexpr Point CORNER[] = {{0, 0}, {30, 0}, {30, 40}};

inline int fails = 0;

inline void check(bool ok, const char* what) {
    if (ok) return;
    std::printf("  FAIL: %s\n", what);
    ++fails;
}

inline bool near(float a, float b) { return std::fabs(a - b) < 1e-4f; }

inline RibbonStyle wide(float width = 8) {
    RibbonStyle s;
    s.fill = paint_solid(0xffffffff);
    s.width = width;
    return s;
}

struct Frame {
    explicit Frame(uint32_t point_room = 16, uint32_t ribbon_room = 4, uint32_t draw_room = 8)
        : points(point_room), shapes(ribbon_room), items(draw_room), keys(draw_room), draws(items, keys),
          list(points, shapes) {}
    std::vector<RibbonPoint> points;
    std::vector<RibbonShape> shapes;
    std::vector<DrawItem> items;
    std::vector<uint64_t> keys;
    DrawList draws;
    RibbonList list;

    bool push(std::span<const Point> path, const RibbonStyle& style = wide(), const ShapePlace& place = {}) {
        return list.push(draws, 0, path, place, style);
    }
    bool untouched() const { return list.shapes().empty() && list.points().empty() && draws.count() == 0; }
};

inline int verdict(const char* name) {
    std::printf("%s: %s\n", name, fails == 0 ? "PASS" : "FAIL");
    return fails == 0 ? 0 : 1;
}

} // namespace render::ribbon_test
