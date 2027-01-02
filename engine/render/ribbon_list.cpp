#include "ribbon_list.hpp"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <limits>

#include "ribbon_bounds.hpp"
#include "ribbon_dash.hpp"
#include "ribbon_texture.hpp"
#include "shape_check.hpp"

namespace render {
namespace {

constexpr float LEAST_STEP = 1.0f / 256;
constexpr float ENDLESS = 1e30f;

struct Laid {
    uint32_t count = 0;
    uint32_t coincident = 0;
    float length = 0;
    bool room = true;
};

bool profile_valid(std::span<const RibbonStop> stops) {
    if (stops.size() > MAX_RIBBON_STOPS) return false;
    float last = 0;
    for (const RibbonStop& s : stops) {
        if (!(s.at >= last && s.at <= 1) || !std::isfinite(s.width) || s.width < 0) return false;
        last = s.at;
    }
    return true;
}

bool style_valid(const RibbonStyle& s) {
    return std::isfinite(s.width) && s.width >= 0 && std::isfinite(s.miter) && s.miter >= 1 && s.from >= 0 &&
           s.from <= s.to && s.to <= 1 && s.fill.kind != PaintKind::None && paint_valid(s.fill) &&
           profile_valid(s.profile) && dash_valid(s.dash) && ribbon_texture_valid(s);
}

float widest(std::span<const RibbonStop> stops) {
    return stops.empty() ? 1 : std::ranges::max(stops, {}, &RibbonStop::width).width;
}

bool tinted(std::span<const RibbonStop> stops) {
    return std::ranges::any_of(stops, [&](const RibbonStop& s) { return s.rgba != stops.front().rgba; });
}

bool path_finite(const RibbonPath& path) {
    for (std::size_t i = 0; i < path.size(); ++i) {
        const Point p = path[i];
        if (!std::isfinite(p.x) || !std::isfinite(p.y)) return false;
    }
    return true;
}

bool start_valid(double start) { return std::abs(start) <= double{std::numeric_limits<float>::max()}; }

float step(const RibbonPoint& a, Point b) { return std::hypot(b.x - a.x, b.y - a.y); }

bool lengthless(const RibbonPath& path, float scale) {
    for (std::size_t i = 1; i < path.size(); ++i) {
        const Point first = path[0], p = path[i];
        if (std::hypot(p.x - first.x, p.y - first.y) * scale >= LEAST_STEP) return false;
    }
    return true;
}

Laid lay(const RibbonPath& path, float scale, bool closed, std::span<RibbonPoint> to) {
    Laid laid;
    bool wrapped = false;
    for (std::size_t i = 0; i < path.size(); ++i) {
        const Point p = path[i];
        const float moved = laid.count == 0 ? 0 : step(to[wrapped ? 0 : laid.count - 1], p);
        if (laid.count != 0 && moved * scale < LEAST_STEP) {
            ++laid.coincident;
            continue;
        }
        if (laid.count == to.size()) {
            const bool home = closed && laid.count != 0 && step(to[0], p) * scale < LEAST_STEP;
            if (home) {
                wrapped = true;
                ++laid.coincident;
                continue;
            }
            laid.room = false;
            return laid;
        }
        laid.length += moved;
        to[laid.count++] = {p.x, p.y, laid.length, 0};
    }
    if (!closed) return laid;
    float back = step(to[laid.count - 1], {to[0].x, to[0].y});
    while (laid.count > 1 && back * scale < LEAST_STEP) {
        --laid.count;
        ++laid.coincident;
        back = step(to[laid.count - 1], {to[0].x, to[0].y});
    }
    laid.length = to[laid.count - 1].along + back;
    return laid;
}

bool vanishing(const RibbonStyle& style, float length, float scale) {
    constexpr float LEAST = std::numeric_limits<float>::min();
    const float shown = style.to - style.from;
    return shown * length < LEAST || shown * (length * scale) < LEAST;
}

void fill_stops(RibbonShape& r, std::span<const RibbonStop> stops) {
    for (uint32_t i = 0; i < MAX_RIBBON_STOPS; ++i) {
        const RibbonStop s = stops.empty() ? RibbonStop{} : stops[std::min<std::size_t>(i, stops.size() - 1)];
        r.stop_at[i] = s.at;
        r.stop_width[i] = s.width;
        r.stop_rgba[i] = s.rgba;
    }
}

RibbonShape shape_of(const RibbonStyle& style, const ShapePlace& place, const Laid& laid, uint32_t first,
                     double start) {
    const float unit = std::hypot(place.dir.x, place.dir.y);
    RibbonShape r{{place.at.x, place.at.y, place.dir.x / unit, place.dir.y / unit}};
    const bool endless = style.closed && style.from == 0 && style.to == 1;
    const float total = laid.length * place.scale, shown = (style.to - style.from) * total;
    r.scale = place.scale;
    r.half = style.width * place.scale / 2;
    r.miter = style.miter;
    r.length = laid.length;
    r.from = endless ? -ENDLESS : style.from * laid.length;
    r.to = endless ? ENDLESS : style.to * laid.length;
    r.profile_from = style.along == RibbonProfile::Whole ? 0 : style.from * total;
    r.profile_rate = 1 / (style.along == RibbonProfile::Whole ? total : shown);
    std::copy(std::begin(style.fill.axis), std::end(style.fill.axis), r.axis);
    std::copy(std::begin(style.fill.texels), std::end(style.fill.texels), r.texels);
    fill_stops(r, style.profile);
    r.flags = static_cast<uint32_t>(style.fill.kind) | (style.soft ? SHAPE_SOFT : 0u) |
              (style.closed ? RIBBON_CLOSED : 0u) | (tinted(style.profile) ? RIBBON_GRAIN : 0u) |
              (style.once ? RIBBON_ONCE : 0u) |
              static_cast<uint32_t>(style.join) << RIBBON_JOIN_SHIFT |
              static_cast<uint32_t>(style.cap) << RIBBON_CAP_SHIFT;
    r.rgba = style.fill.rgba;
    r.rgba_end = style.fill.rgba_end;
    r.first = first;
    r.count = laid.count;
    r.reach = r.half * widest(style.profile);
    r.fade = style.cap == RibbonCap::Butt && !endless ? std::min(shown, 1.0f) : 1;
    r.start = static_cast<float>(start);
    fill_ribbon_dash(r, style, start);
    fill_ribbon_texture(r, style, start);
    return r;
}

} // namespace

bool RibbonList::push(DrawList& draws, int16_t layer, const RibbonPath& path, const ShapePlace& place,
                      const RibbonStyle& style, const ShapeMaterial& material) {
    if (!path_finite(path) || !start_valid(path.start()) || !place_valid(place) || !style_valid(style) ||
        !material_valid(material)) {
        ++rejected_;
        return false;
    }
    const float reach = style.width * place.scale / 2 * widest(style.profile);
    if (!std::isfinite(reach)) {
        ++rejected_;
        return false;
    }
    if (reach == 0 || style.from == style.to || dash_invisible(style)) return true;
    if (lengthless(path, place.scale)) {
        coincident_ += path.empty() ? 0 : static_cast<uint32_t>(path.size() - 1);
        return true;
    }
    const Laid laid = lay(path, place.scale, style.closed, points_.subspan(placed_));
    if (!laid.room) {
        ++dropped_;
        return false;
    }
    if (!std::isfinite(laid.length * place.scale)) {
        ++rejected_;
        return false;
    }
    if (vanishing(style, laid.length, place.scale)) return true;
    if (count_ == shapes_.size()) {
        ++dropped_;
        return false;
    }
    const uint32_t texture = style.fill.kind == PaintKind::Texture ? style.fill.texture : ANY_TEXTURE;
    if (!draws.push(DrawKind::Ribbons, layer, {count_, 1, texture, material.material, count_})) return false;
    RibbonShape& shape = shapes_[count_++];
    shape = shape_of(style, place, laid, placed_, path.start());
    if (material.material != NO_MATERIAL) {
        fill_ribbon_box(shape, points_.subspan(placed_, laid.count));
        std::ranges::copy(material.params.value, shape.params);
    }
    coincident_ += laid.coincident;
    placed_ += laid.count;
    return true;
}

} // namespace render
