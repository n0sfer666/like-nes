#pragma once
#include <cstdint>
#include <vector>

#include "field_golden.hpp"
#include "gpu.hpp"
#include "ribbon_types.hpp"

namespace ribbon_golden {

using field_golden::Spot;

inline constexpr uint32_t CELL = 64;
inline constexpr uint32_t COLUMNS = 8;
inline constexpr uint32_t ROWS = 4;
inline constexpr uint32_t W = CELL * COLUMNS;
inline constexpr uint32_t H = CELL * ROWS;

struct Ribbon {
    const char* name = "";
    std::vector<render::Point> path;
    render::ShapePlace place;
    render::RibbonStyle style;
    std::vector<render::RibbonStop> stops;
};

enum class Rule {
    Right, NoTrim, NoMiterLimit, NoCaps, EachPiece, OtherAnchor, NoThinFade, EncodedGradient, MirroredTurn, HardEdge,
    UnscaledWidth, OpenLoop, NoTint, NoShortFade
};

struct Edge {
    Spot at;
    Spot out;
    bool soft = true;
};

struct Part {
    std::vector<Edge> edges;
    Spot origin;
    double radius = 0;
    Spot dir;
    double along_from = 0, along_to = 0;
};

struct Link {
    std::vector<Part> parts;
    bool joined = false;
};

struct Outline {
    std::vector<Link> links;
    double from = 0, to = 0;
    double profile_from = 0, profile_to = 0;
    double fade = 1;
};

struct Reference {
    std::vector<uint8_t> px;
    std::vector<uint8_t> certain;
};

std::vector<Ribbon> sheet();
double raw_half(const Ribbon& ribbon, const Outline& outline, double along, Rule rule);
field_golden::Color tint(const Ribbon& ribbon, const Outline& outline, double along);
std::vector<double> profile_cuts(const Ribbon& ribbon, const Outline& outline, Rule rule);
Outline outline(const Ribbon& ribbon, Rule rule);
Reference reference(const std::vector<Ribbon>& ribbons, Rule rule, bool srgb);
void watch_allocations();
long watched_allocations();
int check_load(GpuContext& gpu, render::RibbonBuild build);
int check_cull(GpuContext& gpu, render::RibbonBuild build);
int check_depth(GpuContext& gpu, render::RibbonBuild build);
int check_baked(GpuContext& gpu, render::RibbonBuild build);
int check_limits(GpuContext& gpu);

} // namespace ribbon_golden
