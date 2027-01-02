#include <cmath>
#include <cstdlib>
#include <utility>

#include "outline.hpp"

namespace framework::graphics::outline {
namespace {

bool collect(const Outline& shape, const Grid& grid, std::vector<Edge>& edges, ShapeSrc& out, Fault& fault) {
    for (const Contour& c : shape.contours) {
        Loop loop;
        if (!flatten(c, grid, loop, fault)) return false;
        out.points_drawn += static_cast<uint32_t>(loop.size());
        if (!simplify(loop, grid.tolerance / 2)) {
            fault = {"the contour encloses no area", c.start, true, c.line};
            return false;
        }
        out.points_kept += static_cast<uint32_t>(loop.size());
        for (std::size_t i = 0; i < loop.size(); ++i) edges.push_back({loop[i], loop[(i + 1) % loop.size()], 1});
    }
    return true;
}

} // namespace

bool bake_outline(const Outline& shape, const Scale& scale, ShapeSrc& out, Fault& fault, RibbonSrc* stroke) {
    out = ShapeSrc{};
    out.name = shape.name;
    out.min_scale = static_cast<float>(std::ldexp(static_cast<double>(scale.smallest), -16));
    out.max_scale = static_cast<float>(std::ldexp(static_cast<double>(scale.largest), -16));
    Grid grid;
    std::vector<Edge> edges;
    if (!make_grid(shape, scale, grid, fault) || !collect(shape, grid, edges, out, fault)) return false;
    if (!resolve(edges, fault)) {
        fault.at = grid.raw(fault.at);
        return false;
    }
    keep_border(edges, shape.rule);
    std::vector<Loop> loops = trace(edges);
    const int64_t speck = grid.tolerance * grid.tolerance;
    std::erase_if(loops, [&](const Loop& l) { return std::abs(twice_area(l)) <= speck; });
    if (loops.empty()) {
        fault = {"the fill rule leaves nothing to fill", shape.contours.front().start, true, shape.line};
        return false;
    }
    if (!build_mesh(loops, grid, out, fault)) return false;
    if (stroke != nullptr && !trace_stroke(loops, grid, *stroke, fault)) return false;
    if (out.min_x < out.max_x && out.min_y < out.max_y) return true;
    fault = {"the shape is thinner than a float can hold at this place", shape.contours.front().start, true, shape.line};
    return false;
}

} // namespace framework::graphics::outline
