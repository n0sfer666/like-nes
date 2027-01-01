#pragma once
#include <cstdint>
#include <vector>

#include "field_types.hpp"

namespace field_golden {

inline constexpr uint32_t CELL = 48;
inline constexpr uint32_t W = CELL * 6;
inline constexpr uint32_t H = CELL * 5;
inline constexpr uint8_t CLEAR[4] = {40, 60, 90, 255};
inline constexpr uint32_t TEX = 4;

struct Spot {
    double x = 0, y = 0;
};
using Loop = std::vector<Spot>;

struct Part {
    render::Field field;
    std::vector<Loop> loops;
    double fade = 1;
};

struct Shape {
    std::vector<Part> parts;
    render::ShapePlace place;
    render::ShapeStyle style;
    double stroke = 0;
    double stroke_fade = 1;
};

Part circle(Spot c, double r);
Part ellipse(Spot c, double rx, double ry, double turn);
Part ring(Spot c, double inner, double outer);
Part arc(Spot c, double r, double width, double turn, double half);
Part sector(Spot c, double r, double turn, double half);
Part capsule(Spot from, Spot to, double r);
Part rect(Spot c, double hx, double hy, double turn);
Part round_rect(Spot c, double hx, double hy, double corner, double turn);
Part polygon(Spot c, double r, uint32_t sides, double turn);
Part thin(const Part& real, const Part& raised, double fade);
double signed_distance(const Part& part, Spot at);

std::vector<uint8_t> texels();
std::vector<Shape> scene();

enum class Rule {
    Right, CenteredStroke, NoMerge, EncodedGradient, NoThinFade, HardEdge, NoStrokeFade, MirroredTurn,
    LayeredUnion, UnscaledStroke
};

struct Distances {
    int32_t x0 = 0, y0 = 0, x1 = 0, y1 = 0;
    std::vector<double> value;
};

struct Reference {
    std::vector<uint8_t> px;
    std::vector<uint8_t> certain;
};

std::vector<Distances> measure(const std::vector<Shape>& shapes, bool mirrored = false);
Reference reference(const std::vector<Shape>& shapes, const std::vector<Distances>& distances, Rule rule,
                    bool srgb);

struct Color {
    double c[3] = {};
    double a = 0;
};

Color scaled(const Color& v, double by);
Color sum(const Color& a, const Color& b);
Color unpacked(uint32_t rgba, bool keep_encoded = false);
Color painted(const render::ShapePaint& p, Spot at, Rule rule);
void blend(uint8_t* px, const Color& over, bool srgb);
double encoded(double linear);
double decoded(double stored);

} // namespace field_golden
