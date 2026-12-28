#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <numbers>
#include <vector>

#include "field_golden.hpp"
#include "field_golden_frame.hpp"
#include "field_golden_stage.hpp"
#include "golden_target.hpp"

namespace field_golden {
namespace {

constexpr uint32_t WIDE = 1024, ROW = 16, SEGMENTS = 1024;
constexpr double HALVES[][2] = {{500, 2}, {300, 0.5}, {200, 1}, {300, 3}};
constexpr uint32_t ROWS = static_cast<uint32_t>(std::size(HALVES));

Part long_ellipse(double rx, double ry) {
    Part part = ellipse({}, rx, ry, 0);
    Loop& loop = part.loops.front();
    loop.clear();
    for (uint32_t i = 0; i < SEGMENTS; ++i) {
        const double a = 2 * std::numbers::pi * i / SEGMENTS;
        loop.push_back({rx * std::cos(a), ry * std::sin(a)});
    }
    return part;
}

} // namespace

int check_long(GpuContext& gpu) {
    Stage s(ROWS);
    std::vector<Part> parts;
    bool ready = s.init(gpu);
    for (uint32_t i = 0; i < ROWS; ++i) {
        parts.push_back(long_ellipse(HALVES[i][0], HALVES[i][1]));
        const render::ShapePlace place{{WIDE / 2.0f, static_cast<float>(i * ROW) + ROW / 2.0f}};
        ready = s.fields.push(s.draws, 0, parts.back().field, place, {}) && ready;
    }
    if (!ready || !s.close(WIDE, ROW * ROWS)) {
        std::printf("field-golden: FAIL: long ellipses are ready\n");
        return 1;
    }
    const std::vector<uint8_t> px = golden_target::render(
        gpu, [&](WGPURenderPassEncoder pass) { s.draw(pass); }, WIDE, ROW * ROWS, CLEAR);
    uint32_t mismatched = 0;
    int worst = 0;
    for (uint32_t i = 0; i < WIDE * ROW * ROWS; ++i) {
        const double x = i % WIDE + 0.5 - WIDE / 2.0, y = i / WIDE % ROW + 0.5 - ROW / 2.0;
        const double cover = std::clamp(0.5 - signed_distance(parts[i / WIDE / ROW], {x, y}), 0.0, 1.0);
        const int expected = static_cast<int>(std::lround(255 * cover + CLEAR[0] * (1 - cover)));
        const int off = std::abs(int{px[std::size_t{i} * 4]} - expected);
        worst = std::max(worst, off);
        mismatched += off > 2 ? 1u : 0u;
    }
    std::printf("field-golden: long ellipses: %u mismatched, worst %d\n", mismatched, worst);
    if (mismatched != 0) std::printf("field-golden: FAIL: a long thin ellipse keeps its edge\n");
    return mismatched == 0 ? 0 : 1;
}

} // namespace field_golden
