#include <algorithm>
#include <cmath>
#include <initializer_list>
#include <string>

#include "outline_rim.hpp"

namespace framework::graphics::outline {
namespace {

float coordinate(const Grid& grid, int64_t origin, int64_t steps) {
    return static_cast<float>(std::ldexp(static_cast<double>(origin), -16) + grid.units(steps));
}

struct Placed {
    uint32_t outer = 0;
    uint32_t outer_last = 0;
    uint32_t centre = 0;
    uint32_t inner = 0;
    uint32_t inner_last = 0;
};

struct Weaver {
    const Grid& grid;
    const std::vector<Wall>& walls;
    ShapeSrc& out;
    std::vector<uint32_t> order;

    uint32_t vertex(Pt at, int64_t depth, int64_t thick, Pt way) {
        out.vertices.push_back({coordinate(grid, grid.origin.x, at.x), coordinate(grid, grid.origin.y, at.y),
                                static_cast<float>(grid.units(depth)), static_cast<float>(grid.units(thick)),
                                static_cast<int16_t>(way.x), static_cast<int16_t>(way.y)});
        return static_cast<uint32_t>(out.vertices.size() - 1);
    }

    void triangle(std::initializer_list<uint32_t> corners) { order.insert(order.end(), corners); }

    Placed place(const Corner& c) {
        Placed p;
        p.outer = static_cast<uint32_t>(out.vertices.size());
        for (const Pt way : c.outward) p.outer_last = vertex(c.at, 0, c.thick, way);
        p.centre = p.inner = p.inner_last = vertex(c.at, 0, c.thick, {});
        for (uint32_t i = p.outer; i < p.outer_last; ++i) triangle({p.centre, i, i + 1});
        if (c.room == 0) return p;
        p.inner = p.centre + 1;
        for (const Pt at : c.inset()) p.inner_last = vertex(at, clearance(walls, at), c.thick, {});
        for (uint32_t i = p.inner; i < p.inner_last; ++i) triangle({p.centre, i + 1, i});
        return p;
    }

    void strip(const Placed& u, const Placed& v) {
        triangle({u.outer_last, v.outer, v.centre});
        triangle({u.outer_last, v.centre, u.centre});
        if (v.inner != v.centre) triangle({u.centre, v.centre, v.inner});
        if (u.inner != u.centre) triangle({u.centre, v.inner, u.inner_last});
    }

    void rim(const Rim& corners) {
        for (const std::vector<Corner>& loop : corners) {
            std::vector<Placed> placed;
            for (const Corner& c : loop) placed.push_back(place(c));
            for (std::size_t i = 0; i < placed.size(); ++i) strip(placed[i], placed[(i + 1) % placed.size()]);
        }
    }

    std::vector<Ring> rings(const Rim& corners) {
        std::vector<Ring> all;
        for (const std::vector<Corner>& loop : corners) {
            Ring ring;
            for (const Corner& c : loop)
                for (const Pt at : c.inset()) ring.push_back({at, vertex(at, c.thick, c.thick, {})});
            all.push_back(std::move(ring));
        }
        return all;
    }
};

bool weave(const Rim& corners, const std::vector<Wall>& walls, const Grid& grid, ShapeSrc& out,
           std::vector<uint32_t>& order, Pt& stuck) {
    out.vertices.clear();
    Weaver w{grid, walls, out, {}};
    w.rim(corners);
    out.rim_index_count = static_cast<uint32_t>(w.order.size());
    const std::vector<Ring> rings = w.rings(corners);
    const bool filled = out.vertices.size() > MAX_SHAPE_VERTICES || fill(rings, w.order, stuck);
    order = std::move(w.order);
    return filled;
}

void measure(const std::vector<Loop>& loops, const Grid& grid, ShapeSrc& out) {
    Pt low = loops.front().front();
    Pt high = low;
    for (const Loop& l : loops)
        for (const Pt p : l) {
            low = {std::min(low.x, p.x), std::min(low.y, p.y)};
            high = {std::max(high.x, p.x), std::max(high.y, p.y)};
        }
    out.min_x = coordinate(grid, grid.origin.x, low.x);
    out.min_y = coordinate(grid, grid.origin.y, low.y);
    out.max_x = coordinate(grid, grid.origin.x, high.x);
    out.max_y = coordinate(grid, grid.origin.y, high.y);
}

} // namespace

bool build_mesh(const std::vector<Loop>& loops, const Grid& grid, ShapeSrc& out, Fault& fault) {
    Rim rim = make_corners(loops);
    const std::vector<Wall> walls = walls_of(rim);
    measure_thickness(rim, walls);
    settle_rooms(rim, grid.rim);
    std::vector<uint32_t> order;
    Pt stuck;
    if (!weave(rim, walls, grid, out, order, stuck)) {
        fault = {"the contour cannot be split into triangles", grid.raw(stuck), true, 0};
        return false;
    }
    if (out.vertices.size() > MAX_SHAPE_VERTICES || order.size() > MAX_SHAPE_INDICES) {
        fault = {"the shape takes " + std::to_string(out.vertices.size()) + " vertices, the limit is " +
                     std::to_string(MAX_SHAPE_VERTICES),
                 {}, false, 0};
        return false;
    }
    measure(loops, grid, out);
    out.indices.clear();
    for (const uint32_t i : order) out.indices.push_back(static_cast<uint16_t>(i));
    return true;
}

} // namespace framework::graphics::outline
