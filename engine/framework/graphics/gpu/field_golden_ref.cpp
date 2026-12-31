#include <algorithm>
#include <cmath>
#include <limits>

#include "field_golden.hpp"

namespace field_golden {
namespace {

constexpr double DOUBT = 0.01;

struct Color {
    double c[3] = {};
    double a = 0;
};

Color scaled(const Color& v, double by) { return {{v.c[0] * by, v.c[1] * by, v.c[2] * by}, v.a * by}; }
Color sum(const Color& a, const Color& b) {
    return {{a.c[0] + b.c[0], a.c[1] + b.c[1], a.c[2] + b.c[2]}, a.a + b.a};
}

double byte_at(uint32_t rgba, uint32_t channel) { return (rgba >> (24 - 8 * channel) & 255u) / 255.0; }

Color unpacked(uint32_t rgba, bool keep_encoded = false) {
    Color v{{}, byte_at(rgba, 3)};
    for (uint32_t i = 0; i < 3; ++i)
        v.c[i] = (keep_encoded ? byte_at(rgba, i) : decoded(byte_at(rgba, i))) * v.a;
    return v;
}

Spot local_of(const render::ShapePlace& p, double x, double y, bool mirrored) {
    const double dy = mirrored ? -double{p.dir.y} : double{p.dir.y};
    const double fx = (x - double{p.at.x}) / double{p.scale}, fy = (y - double{p.at.y}) / double{p.scale};
    return {fx * double{p.dir.x} + fy * dy, fy * double{p.dir.x} - fx * dy};
}

Color gradient(const render::ShapePaint& p, Spot at, bool in_encoded) {
    const double x = double{p.axis[2]} - double{p.axis[0]}, y = double{p.axis[3]} - double{p.axis[1]};
    const double t =
        std::clamp(((at.x - double{p.axis[0]}) * x + (at.y - double{p.axis[1]}) * y) / (x * x + y * y), 0.0, 1.0);
    Color v = sum(scaled(unpacked(p.rgba, in_encoded), 1 - t), scaled(unpacked(p.rgba_end, in_encoded), t));
    if (in_encoded && v.a > 0)
        for (double& c : v.c) c = decoded(c / v.a) * v.a;
    return v;
}

Color textured(const render::ShapePaint& p, Spot at) {
    static const std::vector<uint8_t> image = texels();
    const double u = double{p.texels[0]} + (at.x - double{p.axis[0]}) * double{p.texels[2]} / double{p.axis[2]};
    const double v = double{p.texels[1]} + (at.y - double{p.axis[1]}) * double{p.texels[3]} / double{p.axis[3]};
    const double tx = std::clamp(std::floor(u), double{p.texels[0]}, double{p.texels[0] + p.texels[2]} - 1);
    const double ty = std::clamp(std::floor(v), double{p.texels[1]}, double{p.texels[1] + p.texels[3]} - 1);
    const uint8_t* px = &image[(static_cast<std::size_t>(ty) * TEX + static_cast<std::size_t>(tx)) * 4];
    const double tint_a = byte_at(p.rgba, 3);
    Color out{{}, px[3] / 255.0 * tint_a};
    for (uint32_t i = 0; i < 3; ++i) out.c[i] = decoded(px[i] / 255.0) * decoded(byte_at(p.rgba, i)) * tint_a;
    return out;
}

Color painted(const render::ShapePaint& p, Spot at, Rule rule) {
    switch (p.kind) {
        case render::PaintKind::None: break;
        case render::PaintKind::Solid: return unpacked(p.rgba);
        case render::PaintKind::Gradient: return gradient(p, at, rule == Rule::EncodedGradient);
        case render::PaintKind::Texture: return textured(p, at);
    }
    return {};
}

Spot merged(const Shape& s, const double* d, Rule rule) {
    const double k = rule == Rule::NoMerge ? 0 : double{s.style.merge};
    Spot all{d[0], s.parts[0].fade};
    for (std::size_t i = 1; i < s.parts.size(); ++i) {
        const double h = k > 0 ? std::clamp(0.5 + 0.5 * (d[i] - all.x) / k, 0.0, 1.0) : (all.x < d[i] ? 1 : 0);
        const double minor = std::min(h, 1 - h);
        const double kept = h > 0.5 ? 1 - 2 * minor * minor : 2 * minor * minor;
        all = {d[i] + (all.x - d[i]) * h - k * h * (1 - h), s.parts[i].fade + (all.y - s.parts[i].fade) * kept};
    }
    if (rule == Rule::NoThinFade) all.y = 1;
    return all;
}

double covered(double d, bool soft) { return soft ? std::clamp(0.5 - d, 0.0, 1.0) : (d < 0 ? 1.0 : 0.0); }

Color shade(const Shape& s, const double* distances, Spot at, Rule rule, bool& certain) {
    const Spot field = merged(s, distances, rule);
    const bool soft = s.style.soft && rule != Rule::HardEdge;
    const double width = rule == Rule::UnscaledStroke ? s.stroke : s.stroke * double{s.place.scale};
    const double d = field.x * double{s.place.scale} - (rule == Rule::CenteredStroke ? width / 2 : 0);
    if (!s.style.soft && (std::abs(d) < DOUBT || std::abs(d + width) < DOUBT)) certain = false;
    const double whole = covered(d, soft);
    double edge = s.stroke > 0 ? whole - covered(d + width, soft) : 0;
    if (rule != Rule::NoStrokeFade) edge *= s.stroke_fade;
    const Color line = unpacked(s.style.stroke_rgba);
    const Color fill = scaled(painted(s.style.fill, at, rule), whole - edge * line.a);
    return scaled(sum(scaled(line, edge), fill), field.y);
}

void blend(uint8_t* px, const Color& over, bool srgb) {
    if (over.a <= 0) return;
    for (uint32_t i = 0; i < 3; ++i) {
        const double below = px[i] / 255.0;
        const double out = srgb ? encoded(over.c[i] + decoded(below) * (1 - over.a))
                                : encoded(std::min(over.c[i] / over.a, 1.0)) * over.a + below * (1 - over.a);
        px[i] = static_cast<uint8_t>(std::lround(std::clamp(out, 0.0, 1.0) * 255));
    }
    px[3] = static_cast<uint8_t>(std::lround((over.a + px[3] / 255.0 * (1 - over.a)) * 255));
}

} // namespace

double encoded(double v) { return v <= 0.0031308 ? v * 12.92 : 1.055 * std::pow(v, 1 / 2.4) - 0.055; }
double decoded(double v) { return v <= 0.04045 ? v / 12.92 : std::pow((v + 0.055) / 1.055, 2.4); }

std::vector<Distances> measure(const std::vector<Shape>& shapes, bool mirrored) {
    std::vector<Distances> all;
    for (std::size_t i = 0; i < shapes.size(); ++i) {
        const auto column = static_cast<int32_t>(i % 6 * CELL), row = static_cast<int32_t>(i / 6 * CELL);
        const auto side = static_cast<int32_t>(CELL);
        Distances d{column, row, column + side, row + side, {}};
        for (int32_t y = d.y0; y < d.y1; ++y)
            for (int32_t x = d.x0; x < d.x1; ++x)
                for (const Part& part : shapes[i].parts)
                    d.value.push_back(signed_distance(part, local_of(shapes[i].place, x + 0.5, y + 0.5, mirrored)));
        all.push_back(std::move(d));
    }
    return all;
}

Reference reference(const std::vector<Shape>& shapes, const std::vector<Distances>& distances, Rule rule,
                    bool srgb) {
    Reference out{std::vector<uint8_t>(std::size_t{W} * H * 4), std::vector<uint8_t>(std::size_t{W} * H, 1)};
    for (std::size_t i = 0; i < out.px.size(); ++i) out.px[i] = CLEAR[i % 4];
    for (std::size_t i = 0; i < shapes.size(); ++i) {
        const Distances& d = distances[i];
        const double* value = d.value.data();
        for (int32_t y = d.y0; y < d.y1; ++y) {
            for (int32_t x = d.x0; x < d.x1; ++x, value += shapes[i].parts.size()) {
                const std::size_t at = static_cast<std::size_t>(y) * W + static_cast<std::size_t>(x);
                const Spot local = local_of(shapes[i].place, x + 0.5, y + 0.5, rule == Rule::MirroredTurn);
                bool certain = true;
                Color c;
                if (rule == Rule::LayeredUnion && shapes[i].parts.size() > 1 && shapes[i].style.merge == 0) {
                    for (std::size_t p = 0; p < shapes[i].parts.size(); ++p) {
                        const Shape alone{{shapes[i].parts[p]}, shapes[i].place, shapes[i].style, 0, 1};
                        blend(&out.px[at * 4], shade(alone, value + p, local, rule, certain), srgb);
                    }
                } else {
                    c = shade(shapes[i], value, local, rule, certain);
                    blend(&out.px[at * 4], c, srgb);
                }
                if (!certain) out.certain[at] = 0;
            }
        }
    }
    return out;
}

} // namespace field_golden
