#include <algorithm>
#include <string>

#include "outline.hpp"

namespace framework::graphics::outline {
namespace {

constexpr int64_t STROKE_PARTS = 4;

bool add(const Loop& line, bool closed, const Grid& grid, RibbonSrc& out, Fault& fault) {
    const std::size_t from = out.points.size();
    if (from + line.size() > MAX_RIBBON_POINTS) {
        fault = {"the lines take more than " + std::to_string(MAX_RIBBON_POINTS) + " points", {}, false, 0};
        return false;
    }
    for (const Pt p : line)
        out.points.push_back({coordinate(grid, grid.origin.x, p.x), coordinate(grid, grid.origin.y, p.y)});
    const RibbonDot first = out.points[from];
    const bool apart = std::any_of(out.points.begin() + static_cast<std::ptrdiff_t>(from), out.points.end(),
                                   [&](const RibbonDot& p) { return p.x != first.x || p.y != first.y; });
    if (!apart) {
        fault = {"the line is shorter than a float can hold at this place", grid.raw(line.front()), true, 0};
        return false;
    }
    out.lines.push_back({static_cast<uint32_t>(line.size()), closed ? 1u : 0u});
    return true;
}

} // namespace

bool trace_stroke(const std::vector<Loop>& border, const Grid& grid, RibbonSrc& out, Fault& fault) {
    for (const Loop& loop : border) {
        out.points_drawn += static_cast<uint32_t>(loop.size());
        Loop line = loop;
        if (!simplify(line, std::max<int64_t>(1, grid.tolerance / STROKE_PARTS))) line = loop;
        if (!add(line, true, grid, out, fault)) return false;
    }
    return true;
}

bool bake_line(const Outline& ribbon, const Scale& scale, RibbonSrc& out, Fault& fault) {
    Grid grid;
    if (!make_grid(ribbon, scale, grid, fault)) return false;
    for (const Contour& c : ribbon.contours) {
        Loop line;
        if (!flatten(c, grid, line, fault)) return false;
        out.points_drawn += static_cast<uint32_t>(line.size());
        const bool kept = simplify(line, grid.tolerance / 2, c.closed);
        if (!kept || (line.size() == 2 && line.front() == line.back())) {
            fault = {c.closed ? "a closed line needs three points that do not lie on one line" : "the line has no length",
                     c.start, true, c.line};
            return false;
        }
        if (!add(line, c.closed, grid, out, fault)) {
            fault.line = c.line;
            return false;
        }
    }
    return true;
}

} // namespace framework::graphics::outline
