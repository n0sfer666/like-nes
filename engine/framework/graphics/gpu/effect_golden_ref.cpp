#include <algorithm>
#include <cmath>
#include <cstddef>
#include <utility>

#include "effect_golden.hpp"

namespace effect_golden {
namespace {

struct Rgba {
    double r = 0, g = 0, b = 0, a = 0;
};

double to_linear(double c) {
    return c <= 0.04045 ? c / 12.92 : std::pow((c + 0.055) / 1.055, 2.4);
}

double to_srgb(double c) {
    return c <= 0.0031308 ? c * 12.92 : 1.055 * std::pow(c, 1.0 / 2.4) - 0.055;
}

template <class F>
Rgba each(const Rgba& c, F f) {
    return {f(c.r), f(c.g), f(c.b), c.a};
}

Rgba scaled(const Rgba& c, double k) { return {c.r * k, c.g * k, c.b * k, c.a * k}; }

double mix(double a, double b, double t) { return a * (1 - t) + b * t; }

Rgba straight(const Picture& p, double x, double y) {
    const std::size_t i = (static_cast<std::size_t>(y) % p.h * p.w + static_cast<std::size_t>(x) % p.w) * 4;
    return {p.px[i] / 255.0, p.px[i + 1] / 255.0, p.px[i + 2] / 255.0, p.px[i + 3] / 255.0};
}

Rgba premultiplied(const Rgba& c) {
    const Rgba lin = each(c, to_linear);
    return {lin.r * c.a, lin.g * c.a, lin.b * c.a, c.a};
}

struct Sampler {
    const Pictures& from;
    Rule rule = Rule::Right;

    Rgba at(const render::Quad& q, double x, double y) const {
        const bool leak = rule == Rule::NeighbourLeak;
        const double x0 = leak ? 0 : double{q.tx}, x1 = leak ? from.atlas.w : double{q.tx} + double{q.tw};
        if (x < x0 || x >= x1 || y < 0 || y >= double{q.th}) return {};
        return premultiplied(straight(from.atlas, x, y));
    }

    double noise_at(double x, double y) const {
        const double v = straight(from.noise, x, y).r;
        return rule == Rule::NoiseDecoded ? to_linear(v) : v;
    }

    Rgba tone_at(double x, double y) const {
        const Rgba c = straight(from.tone, x, y);
        if (rule == Rule::ToneStraight) return each(c, to_linear);
        const Rgba right = premultiplied(c);
        return rule == Rule::ToneRaw ? each(right, to_srgb) : right;
    }
};

Rgba tint_of(const render::Quad& q) {
    const auto part = [&q](uint32_t shift) { return ((q.rgba >> shift) & 0xffu) / 255.0; };
    return {part(24), part(16), part(8), part(0)};
}

Rgba tinted(const Rgba& c, const Rgba& tint) {
    const Rgba t = each(tint, to_linear);
    return scaled({c.r * t.r, c.g * t.g, c.b * t.b, c.a}, tint.a);
}

Rgba flash(const Rgba& c, const render::QuadParams& p, Rule rule) {
    if (c.a == 0) return {};
    const double t = double{p.value[4]} * double{p.value[3]};
    const auto one = [&](double have, double want) {
        if (rule == Rule::GammaMix) return to_linear(mix(to_srgb(have / c.a), want, t)) * c.a;
        return mix(have, to_linear(want) * c.a, t);
    };
    return {one(c.r, p.value[0]), one(c.g, p.value[1]), one(c.b, p.value[2]), c.a};
}

Rgba ring(const render::QuadParams& p, double strength) {
    const Rgba c = each(Rgba{p.value[0], p.value[1], p.value[2], 1}, to_linear);
    return scaled(c, p.value[3] * strength);
}

Rgba outline(const Sampler& s, const Item& it, const render::QuadParams& p, double x, double y) {
    const Rgba tint = tint_of(it.quad), here = s.at(it.quad, x, y);
    if (here.a > 0.5) return tinted(here, tint);
    double r = std::floor(double{p.value[4]} + 0.5);
    if (s.rule == Rule::ScreenPixels) r *= double{it.quad.tw} / double{it.quad.w};
    double near = 0;
    for (const double dx : {-r, 0.0, r})
        for (const double dy : {-r, 0.0, r})
            near = std::max(near, s.at(it.quad, std::floor(x + dx), std::floor(y + dy)).a);
    return near > 0.5 ? ring(p, tint.a) : Rgba{};
}

Rgba dissolve(const Sampler& s, const Rgba& c, const render::QuadParams& p, double x, double y) {
    const double n = s.noise_at(x, y);
    if (n < double{p.value[4]}) return {};
    if (n < double{p.value[4]} + double{p.value[5]}) return ring(p, c.a);
    return c;
}

Rgba shade(const Sampler& s, const Item& it, const render::QuadParams& p, double x, double y) {
    const Rgba c = tinted(s.at(it.quad, x, y), tint_of(it.quad));
    if (it.effect == Effect::Flash) return flash(c, p, s.rule);
    if (it.effect == Effect::Outline) return outline(s, it, p, x, y);
    const double in_x = x - double{it.quad.tx}, in_y = y - double{it.quad.ty};
    if (it.effect == Effect::Dissolve) return dissolve(s, c, p, in_x, in_y);
    if (it.effect == Effect::Tone) return scaled(s.tone_at(in_x, in_y), c.a);
    return c;
}

bool texel_of(const render::Quad& q, double px, double py, Rule rule, double& x, double& y) {
    const double cx = px - (double{q.x} + double{q.w} / 2), cy = py - (double{q.y} + double{q.h} / 2);
    double u = (cx * double{q.dx} + cy * double{q.dy}) / double{q.w} + 0.5;
    double v = (cy * double{q.dx} - cx * double{q.dy}) / double{q.h} + 0.5;
    if (u < 0 || u >= 1 || v < 0 || v >= 1) return false;
    if (rule != Rule::FlipBlind) {
        if ((q.flip & 2u) != 0) v = 1 - v;
        if ((q.flip & 4u) != 0) u = 1 - u;
        if ((q.flip & 1u) != 0) std::swap(u, v);
    }
    x = double{q.tx} + std::floor(u * double{q.tw});
    y = double{q.ty} + std::floor(v * double{q.th});
    return true;
}

uint8_t byte(double v) { return static_cast<uint8_t>(std::lround(std::clamp(v, 0.0, 1.0) * 255)); }

} // namespace

std::vector<uint8_t> reference(const Pictures& from, std::span<const Item> items, bool srgb, Rule rule) {
    const Sampler s{from, rule};
    Rgba clear{CLEAR[0] / 255.0, CLEAR[1] / 255.0, CLEAR[2] / 255.0, 1};
    if (srgb) clear = each(clear, to_linear);
    std::vector<uint8_t> out;
    for (uint32_t i = 0; i < W * H; ++i) {
        Rgba back = clear;
        for (std::size_t k = 0; k < items.size(); ++k) {
            double x = 0, y = 0;
            if (!texel_of(items[k].quad, i % W + 0.5, i / W + 0.5, rule, x, y)) continue;
            const std::size_t taken = rule == Rule::ParamsShifted ? (k + 1) % items.size() : k;
            Rgba c = shade(s, items[k], items[taken].params, x, y);
            if (c.a <= 0) continue;
            if (!srgb) {
                const double a = c.a;
                c = each(c, [a](double v) { return to_srgb(std::min(v / a, 1.0)) * a; });
            }
            const double keep = 1 - c.a;
            back = {c.r + back.r * keep, c.g + back.g * keep, c.b + back.b * keep, 1};
        }
        if (srgb) back = each(back, to_srgb);
        out.insert(out.end(), {byte(back.r), byte(back.g), byte(back.b), 255});
    }
    return out;
}

} // namespace effect_golden
