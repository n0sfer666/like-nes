#pragma once
#include <compare>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "ribbon_bake.hpp"
#include "shape_bake.hpp"

namespace framework::graphics::outline {

struct Pt {
    int64_t x = 0;
    int64_t y = 0;
    auto operator<=>(const Pt&) const = default;
};

constexpr Pt operator+(Pt a, Pt b) { return {a.x + b.x, a.y + b.y}; }
constexpr Pt operator-(Pt a, Pt b) { return {a.x - b.x, a.y - b.y}; }
constexpr int64_t cross(Pt a, Pt b) { return a.x * b.y - a.y * b.x; }
constexpr int64_t dot(Pt a, Pt b) { return a.x * b.x + a.y * b.y; }
constexpr int64_t turn(Pt a, Pt b, Pt c) { return cross(b - a, c - a); }
constexpr int32_t sign(int64_t v) { return v > 0 ? 1 : (v < 0 ? -1 : 0); }
constexpr bool on_segment(Pt a, Pt b, Pt p) { return turn(a, b, p) == 0 && dot(a - p, b - p) <= 0; }

int64_t root(int64_t square);
int64_t divide(int64_t num, int64_t den);

struct Curve {
    Pt p[4];
    uint32_t order = 1;
};

struct Contour {
    std::vector<Curve> curves;
    Pt start;
    uint32_t line = 0;
    bool closed = true;
};

struct Fault {
    std::string message;
    Pt at;
    bool placed = false;
    uint32_t line = 0;
};

enum class Rule : uint32_t { EvenOdd, NonZero };
enum class Ends : uint32_t { Closed, Any };

struct Outline {
    std::string noun = "shape";
    std::string name;
    Rule rule = Rule::EvenOdd;
    uint32_t line = 0;
    std::vector<Contour> contours;
};

struct Scale {
    int64_t smallest = 0;
    int64_t largest = 0;
};

struct Grid {
    Pt origin;
    int32_t shift = 0;
    int64_t tolerance = 0;
    int64_t rim = 0;

    Pt snap(Pt raw) const;
    Pt raw(Pt grid) const;
    double units(int64_t steps) const;
};

struct Edge {
    Pt a;
    Pt b;
    int32_t wind = 1;
    auto operator<=>(const Edge&) const = default;
};

struct Node {
    Pt at;
    uint32_t vertex = 0;
};

using Loop = std::vector<Pt>;
using Ring = std::vector<Node>;

inline constexpr std::size_t MAX_EDGES = 8192;
inline constexpr std::size_t MAX_CURVE_POINTS = 16384;

bool read_path(std::string_view d, uint32_t line, std::size_t column, Ends ends, std::vector<Contour>& out,
               std::string& error);
bool make_grid(const Outline& shape, const Scale& scale, Grid& out, Fault& fault);
bool flatten(const Contour& contour, const Grid& grid, Loop& out, Fault& fault);
bool simplify(Loop& loop, int64_t tolerance, bool closed = true);
float coordinate(const Grid& grid, int64_t origin, int64_t steps);
bool resolve(std::vector<Edge>& edges, Fault& fault);
void keep_border(std::vector<Edge>& edges, Rule rule);
std::vector<Loop> trace(const std::vector<Edge>& border);
int64_t twice_area(const Loop& loop);
bool clip_ears(const Ring& ring, std::vector<uint32_t>& out);
void shorten_diagonals(const Ring& ring, std::span<uint32_t> order);
bool fill(const std::vector<Ring>& rings, std::vector<uint32_t>& out, Pt& stuck);
bool build_mesh(const std::vector<Loop>& loops, const Grid& grid, ShapeSrc& out, Fault& fault);
bool bake_outline(const Outline& shape, const Scale& scale, ShapeSrc& out, Fault& fault, RibbonSrc* stroke = nullptr);
bool bake_line(const Outline& ribbon, const Scale& scale, RibbonSrc& out, Fault& fault);
bool trace_stroke(const std::vector<Loop>& border, const Grid& grid, RibbonSrc& out, Fault& fault);

} // namespace framework::graphics::outline
