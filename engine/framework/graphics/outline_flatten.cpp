#include <algorithm>
#include <cmath>
#include <utility>

#include "outline.hpp"

namespace framework::graphics::outline {
namespace {

constexpr int64_t EXTENT = int64_t{1} << 20;
constexpr int64_t MAX_PIXELS = 4096;
constexpr int32_t MAX_SHIFT = 20;
constexpr int64_t TOLERANCE_PARTS = 10;

int64_t scaled(int32_t power, int64_t den) {
    return power < 0 ? 0 : std::min(EXTENT, (int64_t{1} << power) / den);
}

int64_t bend(Pt a, Pt b, Pt c) { return std::abs(a.x - 2 * b.x + c.x) + std::abs(a.y - 2 * b.y + c.y); }

int64_t pieces(const Curve& c, int64_t tolerance) {
    if (c.order == 1) return 1;
    const int64_t error = c.order == 2 ? bend(c.p[0], c.p[1], c.p[2])
                                       : 3 * std::max(bend(c.p[0], c.p[1], c.p[2]), bend(c.p[1], c.p[2], c.p[3]));
    return std::max<int64_t>(1, root(error / (4 * tolerance)) + 1);
}

int64_t point_on(const int64_t (&v)[4], uint32_t order, int64_t i, int64_t n) {
    const int64_t j = n - i;
    if (order == 1) return divide(v[0] * j + v[1] * i, n);
    if (order == 2) return divide(v[0] * j * j + 2 * v[1] * j * i + v[2] * i * i, n * n);
    return divide(v[0] * j * j * j + 3 * v[1] * j * j * i + 3 * v[2] * j * i * i + v[3] * i * i * i, n * n * n);
}

bool near_line(Pt a, Pt b, Pt p, int64_t tolerance) {
    const Pt along = b - a;
    const Pt to = p - a;
    const int64_t length = dot(along, along);
    const int64_t reach = dot(along, to);
    if (length == 0 || reach <= 0) return dot(to, to) <= tolerance * tolerance;
    if (reach >= length) return dot(p - b, p - b) <= tolerance * tolerance;
    return std::abs(cross(along, to)) <= tolerance * root(length);
}

int64_t apart(Pt a, Pt b, Pt p) {
    const Pt along = b - a;
    const int64_t length = dot(along, along);
    const int64_t reach = dot(along, p - a);
    if (length == 0 || reach <= 0) return root(dot(p - a, p - a));
    if (reach >= length) return root(dot(p - b, p - b));
    return std::abs(cross(along, p - a)) / std::max<int64_t>(1, root(length));
}

std::size_t farthest(const Loop& loop) {
    std::size_t far = 0;
    int64_t best = 0;
    for (std::size_t i = 1; i < loop.size(); ++i)
        if (const int64_t d = dot(loop[i] - loop[0], loop[i] - loop[0]); d > best) {
            best = d;
            far = i;
        }
    return far;
}

} // namespace

int64_t root(int64_t square) {
    if (square <= 0) return 0;
    auto guess = static_cast<int64_t>(std::sqrt(static_cast<double>(square)));
    while (guess * guess > square) --guess;
    while ((guess + 1) * (guess + 1) <= square) ++guess;
    return guess;
}

int64_t divide(int64_t num, int64_t den) {
    if (den < 0) return divide(-num, -den);
    return num < 0 ? -((-num + den / 2) / den) : (num + den / 2) / den;
}

Pt Grid::snap(Pt raw) const {
    const Pt from = raw - origin;
    if (shift >= 0) return {from.x << shift, from.y << shift};
    const int64_t half = int64_t{1} << (-shift - 1);
    return {(from.x + half) >> -shift, (from.y + half) >> -shift};
}

Pt Grid::raw(Pt grid) const {
    if (shift < 0) return {origin.x + (grid.x << -shift), origin.y + (grid.y << -shift)};
    return {origin.x + (grid.x >> shift), origin.y + (grid.y >> shift)};
}

double Grid::units(int64_t steps) const { return std::ldexp(static_cast<double>(steps), -shift - 16); }

float coordinate(const Grid& grid, int64_t origin, int64_t steps) {
    return static_cast<float>(std::ldexp(static_cast<double>(origin), -16) + grid.units(steps));
}

bool make_grid(const Outline& shape, const Scale& scale, Grid& out, Fault& fault) {
    Pt low = shape.contours.front().start;
    Pt high = low;
    for (const Contour& c : shape.contours)
        for (const Curve& k : c.curves)
            for (uint32_t i = 0; i <= k.order; ++i) {
                low = {std::min(low.x, k.p[i].x), std::min(low.y, k.p[i].y)};
                high = {std::max(high.x, k.p[i].x), std::max(high.y, k.p[i].y)};
            }
    const int64_t extent = std::max(high.x - low.x, high.y - low.y);
    if (extent == 0) {
        fault = {"every point of the " + shape.noun + " is the same", low, true, shape.line};
        return false;
    }
    if (extent > ((MAX_PIXELS << 32) / scale.largest)) {
        fault = {"the " + shape.noun + " is over " + std::to_string(MAX_PIXELS) + " pixels a side at its largest scale", high, true,
                 shape.line};
        return false;
    }
    int32_t shift = MAX_SHIFT;
    while (shift > 0 && (extent << shift) > EXTENT) --shift;
    while (shift <= 0 && (extent >> -shift) >= EXTENT) --shift;
    out.origin = low;
    out.shift = shift;
    out.tolerance = scaled(32 + shift, scale.largest * TOLERANCE_PARTS);
    out.rim = scaled(31 + shift, scale.smallest);
    return true;
}

bool flatten(const Contour& contour, const Grid& grid, Loop& out, Fault& fault) {
    out.assign(1, grid.snap(contour.start));
    const int64_t half = std::max<int64_t>(1, grid.tolerance / 2);
    for (const Curve& raw : contour.curves) {
        Curve c = raw;
        for (uint32_t i = 0; i <= c.order; ++i) c.p[i] = grid.snap(raw.p[i]);
        const int64_t n = pieces(c, half);
        if (out.size() + static_cast<std::size_t>(n) > MAX_CURVE_POINTS) {
            fault = {"the contour takes more than " + std::to_string(MAX_CURVE_POINTS) + " points", raw.p[0], true,
                     contour.line};
            return false;
        }
        const int64_t x[4] = {c.p[0].x, c.p[1].x, c.p[2].x, c.p[3].x};
        const int64_t y[4] = {c.p[0].y, c.p[1].y, c.p[2].y, c.p[3].y};
        for (int64_t i = 1; i <= n; ++i) {
            const Pt p{point_on(x, c.order, i, n), point_on(y, c.order, i, n)};
            if (p != out.back()) out.push_back(p);
        }
    }
    while (contour.closed && out.size() > 1 && out.back() == out.front()) out.pop_back();
    return true;
}

bool simplify(Loop& loop, int64_t tolerance, bool closed) {
    const std::size_t least = closed ? 3 : 2;
    if (loop.size() < least) return false;
    const std::size_t n = loop.size();
    const std::size_t far = closed ? farthest(loop) : n - 1;
    std::vector<uint8_t> keep(n, 0);
    keep[0] = keep[far] = 1;
    std::vector<std::pair<std::size_t, std::size_t>> spans{{0, far}, {far, closed ? n : far}};
    while (!spans.empty()) {
        const auto [from, to] = spans.back();
        spans.pop_back();
        std::size_t worst = 0;
        int64_t depth = -1;
        for (std::size_t i = from + 1; i < to; ++i) {
            if (near_line(loop[from], loop[to % n], loop[i], tolerance)) continue;
            if (const int64_t d = apart(loop[from], loop[to % n], loop[i]); d > depth) {
                depth = d;
                worst = i;
            }
        }
        if (depth < 0) continue;
        keep[worst] = 1;
        spans.emplace_back(from, worst);
        spans.emplace_back(worst, to);
    }
    Loop left;
    for (std::size_t i = 0; i < n; ++i)
        if (keep[i] != 0) left.push_back(loop[i]);
    loop = std::move(left);
    return loop.size() >= least;
}

} // namespace framework::graphics::outline
