#include <algorithm>
#include <cmath>
#include <initializer_list>
#include <string>

#include "outline_thick.hpp"

namespace framework::graphics::outline {
namespace {

float coordinate(const Grid& grid, int64_t origin, int64_t steps) {
    return static_cast<float>(std::ldexp(static_cast<double>(origin), -16) + grid.units(steps));
}

struct Placed {
    uint32_t outer = 0;
    uint32_t outer_last = 0;
    uint32_t centre = 0;
    uint32_t centre_last = 0;
    uint32_t inner = 0;
    uint32_t inner_last = 0;
};

struct Inset {
    Pt at;
    int64_t depth = 0;
    int64_t thick = 0;
};

std::vector<Inset> insets(const Corner& c, const std::vector<Wall>& walls) {
    std::vector<Inset> out;
    for (const Pt at : c.inset())
        out.push_back({at, c.room == 0 ? 0 : clearance(walls, at), std::max(c.before, c.after)});
    if (out.size() == 1 && c.before != c.after) out.push_back(out.front());
    if (out.size() > 1) {
        out.front().thick = c.before;
        out.back().thick = c.after;
    }
    for (Inset& i : out) i.thick = std::max(i.thick, i.depth);
    return out;
}

std::vector<Inset> merged(const std::vector<Inset>& all) {
    std::vector<Inset> out;
    for (const Inset& i : all) {
        if (out.empty() || out.back().at != i.at) out.push_back(i);
        else out.back().thick = std::max(out.back().thick, i.thick);
    }
    return out;
}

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
        const bool split = c.before != c.after;
        std::vector<Pt> outward = c.outward;
        if (split && outward.size() == 1) outward.push_back(outward.front());
        Placed p;
        p.outer = static_cast<uint32_t>(out.vertices.size());
        for (std::size_t i = 0; i < outward.size(); ++i)
            p.outer_last = vertex(c.at, 0, i == 0 ? c.before : c.after, outward[i]);
        p.centre = p.centre_last = vertex(c.at, 0, c.before, {});
        if (split) p.centre_last = vertex(c.at, 0, c.after, {});
        for (uint32_t i = p.outer; c.convex && i < p.outer_last; ++i) triangle({p.centre, i, i + 1});
        p.inner = p.centre;
        p.inner_last = p.centre_last;
        if (c.room == 0) return p;
        p.inner = p.centre_last + 1;
        const std::vector<Inset> inset = insets(c, walls);
        for (std::size_t i = 0; i < inset.size(); ++i) {
            p.inner_last = vertex(inset[i].at, inset[i].depth, inset[i].thick, {});
            if (i > 0 && inset[i].at != inset[i - 1].at) triangle({p.centre, p.inner_last, p.inner_last - 1});
        }
        return p;
    }

    void strip(const Placed& u, const Placed& v) {
        triangle({u.outer_last, v.outer, v.centre});
        triangle({u.outer_last, v.centre, u.centre_last});
        if (v.inner != v.centre) triangle({u.centre_last, v.centre, v.inner});
        if (u.inner != u.centre) triangle({u.centre_last, v.inner, u.inner_last});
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
                for (const Inset& i : merged(insets(c, walls)))
                    if (ring.empty() || ring.back().at != i.at)
                        ring.push_back({i.at, vertex(i.at, (i.depth + i.thick) / 2, i.thick, {})});
            all.push_back(std::move(ring));
        }
        return all;
    }
};

bool weave(const Rim& corners, const Grid& grid, ShapeSrc& out, std::vector<uint32_t>& order, Pt& stuck) {
    const std::vector<Wall> walls = walls_of(corners);
    out.vertices.clear();
    Weaver w{grid, walls, out, {}};
    w.rim(corners);
    out.rim_index_count = static_cast<uint32_t>(w.order.size());
    const std::vector<Ring> rings = w.rings(corners);
    const bool filled = out.vertices.size() > MAX_SHAPE_VERTICES || fill(rings, w.order, stuck);
    order = std::move(w.order);
    return filled;
}

bool weave_relieved(const Rim& plain, const Grid& grid, ShapeSrc& out, std::vector<uint32_t>& order, Pt& stuck) {
    Rim relieved = plain;
    if (relieve_corners(relieved, grid.rim)) {
        settle_rooms(relieved);
        if (weave(relieved, grid, out, order, stuck) && out.vertices.size() <= MAX_SHAPE_VERTICES) return true;
    }
    return weave(plain, grid, out, order, stuck);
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

std::size_t fewest_vertices(const Rim& rim) {
    std::size_t count = 0;
    for (const std::vector<Corner>& loop : rim)
        for (const Corner& c : loop) count += c.outward.size() + 2;
    return count;
}

bool too_many(std::size_t vertices, Fault& fault) {
    if (vertices <= MAX_SHAPE_VERTICES) return false;
    fault = {"the shape takes at least " + std::to_string(vertices) + " vertices, the limit is " +
                 std::to_string(MAX_SHAPE_VERTICES),
             {}, false, 0};
    return true;
}

} // namespace

bool build_mesh(const std::vector<Loop>& loops, const Grid& grid, ShapeSrc& out, Fault& fault) {
    Rim rim = make_corners(loops);
    if (too_many(fewest_vertices(rim), fault)) return false;
    measure_thickness(rim, walls_of(rim), grid.rim);
    open_rooms(rim, grid.rim);
    settle_rooms(rim);
    std::vector<uint32_t> order;
    Pt stuck;
    if (!weave_relieved(rim, grid, out, order, stuck)) {
        fault = {"the contour cannot be split into triangles", grid.raw(stuck), true, 0};
        return false;
    }
    if (too_many(out.vertices.size(), fault)) return false;
    measure(loops, grid, out);
    out.indices.clear();
    for (const uint32_t i : order) out.indices.push_back(static_cast<uint16_t>(i));
    return true;
}

} // namespace framework::graphics::outline
