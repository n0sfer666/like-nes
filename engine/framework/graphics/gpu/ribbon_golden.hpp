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
inline constexpr uint32_t ROWS = 6;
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
    UnscaledWidth, OpenLoop, NoTint, NoShortFade, NoDash, NoDashCaps, DashFromVisible, DashBackwards, UnscaledDash,
    UnfittedDash, DashPastEnd, NoDashFade, FlatTexture, UnfittedTexture, UnscaledTexture, UnsqueezedTexture,
    MirroredTexture, TextureFromVisible, TextureCutAtCap, LayeredOnce, TouchedOnce, LastOnce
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
    double onward = 0;
    Spot next;
};

struct Dash {
    double from = 0, to = 0;
};

struct Hit {
    double distance = 0;
    double along = 0;
    double walked = 0, away = 0;
    double side = 1;
    std::size_t link = 0;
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
    std::vector<Dash> dashes;
    double dash_level = 1;
    bool dash_tone = false;
    double repeat = 0;
};

struct Reference {
    std::vector<uint8_t> px;
    std::vector<uint8_t> certain;
};

std::vector<Ribbon> sheet();
double raw_half(const Ribbon& ribbon, const Outline& outline, double along, Rule rule);
field_golden::Color tint(const Ribbon& ribbon, const Outline& outline, double along);
std::vector<double> profile_cuts(const Ribbon& ribbon, const Outline& outline, Rule rule);
void lay_dashes(const Ribbon& ribbon, double total, bool endless, Rule rule, Outline& outline);
double dashed(const Ribbon& ribbon, const Outline& outline, const Hit& hit, double cover, Rule rule);
double repeat_of(const Ribbon& ribbon, double total, Rule rule);
field_golden::Color textured(const Ribbon& ribbon, const Outline& outline, const Hit& hit, Rule rule);
Outline outline(const Ribbon& ribbon, Rule rule);
Reference reference(const std::vector<Ribbon>& ribbons, Rule rule, bool srgb);
void watch_allocations();
long watched_allocations();
int check_load(GpuContext& gpu, render::RibbonBuild build);
int check_cull(GpuContext& gpu, render::RibbonBuild build);
int check_depth(GpuContext& gpu, render::RibbonBuild build);
int check_once(GpuContext& gpu, render::RibbonBuild build);
int check_baked(GpuContext& gpu, render::RibbonBuild build);
int check_limits(GpuContext& gpu);

} // namespace ribbon_golden
