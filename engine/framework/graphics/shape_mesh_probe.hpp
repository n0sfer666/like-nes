#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <map>
#include <utility>
#include <vector>

#include "outline.hpp"

namespace shape_probe {

using framework::graphics::ShapeSrc;
using framework::graphics::ShapeVertex;
namespace ol = framework::graphics::outline;

using Spot = std::pair<double, double>;
using Side = std::pair<Spot, Spot>;

inline double turn(Spot a, Spot b, Spot c) {
    return (b.first - a.first) * (c.second - a.second) - (b.second - a.second) * (c.first - a.first);
}

inline double away(const Side& s, Spot p) {
    const double x = s.second.first - s.first.first, y = s.second.second - s.first.second;
    const double t = ((p.first - s.first.first) * x + (p.second - s.first.second) * y) / (x * x + y * y);
    const double k = std::clamp(t, 0.0, 1.0);
    return std::hypot(p.first - s.first.first - k * x, p.second - s.first.second - k * y);
}

struct Mesh {
    const ShapeSrc& src;
    std::vector<Side> border;
    bool upright = true;

    static bool outer(const ShapeVertex& v) { return v.out_x != 0 || v.out_y != 0; }
    static Spot spot(const ShapeVertex& v) { return {double{v.x}, double{v.y}}; }
    const ShapeVertex& at(std::size_t i) const { return src.vertices[src.indices[i]]; }
    bool solid(std::size_t t) const { return !outer(at(t)) && !outer(at(t + 1)) && !outer(at(t + 2)); }

    explicit Mesh(const ShapeSrc& s) : src(s) {
        std::map<Side, int> open;
        for (std::size_t t = 0; t < src.indices.size(); t += 3) {
            if (!solid(t)) continue;
            upright = upright && turn(spot(at(t)), spot(at(t + 1)), spot(at(t + 2))) > 0;
            for (std::size_t k = 0; k < 3; ++k) {
                const Side one{spot(at(t + k)), spot(at(t + (k + 1) % 3))};
                const Side back{one.second, one.first};
                if (const auto it = open.find(back); it != open.end()) {
                    if (--it->second == 0) open.erase(it);
                } else {
                    ++open[one];
                }
            }
        }
        for (const auto& [side, count] : open) border.insert(border.end(), static_cast<std::size_t>(count), side);
    }

    std::vector<Side> strips() const {
        std::vector<Side> out;
        for (std::size_t t = 0; t < src.rim_index_count; t += 3)
            for (std::size_t k = 0; k < 3; ++k) {
                const ShapeVertex& a = at(t + k);
                const ShapeVertex& b = at(t + (k + 1) % 3);
                const ShapeVertex& c = at(t + (k + 2) % 3);
                if (!outer(a) && !outer(b) && outer(c)) out.push_back({spot(b), spot(a)});
            }
        std::ranges::sort(out);
        return out;
    }

    bool fits() const {
        const double half = std::min(src.max_x - src.min_x, src.max_y - src.min_y) / 2;
        return std::ranges::all_of(src.vertices, [&](const ShapeVertex& v) { return v.thick <= half * 1.02 + 0.01; });
    }

    int covers(Spot p) const {
        int hits = 0;
        for (std::size_t t = 0; t < src.indices.size(); t += 3) {
            if (!solid(t)) continue;
            const Spot a = spot(at(t)), b = spot(at(t + 1)), c = spot(at(t + 2));
            hits += turn(a, b, p) > 0 && turn(b, c, p) > 0 && turn(c, a, p) > 0 ? 1 : 0;
        }
        return hits;
    }
};

struct Sketch {
    ol::Outline shape;
    std::vector<Side> sides;

    void contour(const std::vector<ol::Pt>& p) {
        ol::Contour c;
        c.start = p[0];
        for (std::size_t i = 0; i < p.size(); ++i) {
            const ol::Pt q = p[(i + 1) % p.size()];
            c.curves.push_back({{p[i], q, {}, {}}, 1});
            if (p[i] != q) sides.push_back({units(p[i]), units(q)});
        }
        shape.contours.push_back(c);
    }

    static Spot units(ol::Pt p) {
        return {static_cast<double>(p.x) / 65536.0, static_cast<double>(p.y) / 65536.0};
    }

    bool filled(Spot p) const {
        int wind = 0;
        for (const Side& s : sides) {
            const bool up = s.first.second <= p.second && s.second.second > p.second;
            const bool down = s.second.second <= p.second && s.first.second > p.second;
            if (up && turn(s.first, s.second, p) > 0) ++wind;
            if (down && turn(s.first, s.second, p) < 0) --wind;
        }
        return shape.rule == ol::Rule::EvenOdd ? (wind & 1) != 0 : wind != 0;
    }

    double nearest(Spot p) const {
        double best = 1e9;
        for (const Side& s : sides) best = std::min(best, away(s, p));
        return best;
    }
};

} // namespace shape_probe
