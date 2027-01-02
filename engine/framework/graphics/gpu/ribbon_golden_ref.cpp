#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <limits>

#include "ribbon_golden.hpp"
#include "ribbon_golden_plane.hpp"

namespace ribbon_golden {
namespace {

using field_golden::Color;

constexpr double SHIFT = 1.0 / 128;
constexpr int JUMP = 16;
constexpr double NOWHERE = std::numeric_limits<double>::infinity();

double distance_to(const Part& part, Spot p) {
    double worst = part.radius > 0 ? length(minus(p, part.origin)) - part.radius : -NOWHERE;
    for (const Edge& e : part.edges) {
        const double d = dot(minus(p, e.at), e.out);
        if (!e.soft && d > 1e-9) return NOWHERE;
        if (e.soft) worst = std::max(worst, d);
    }
    return worst;
}

double away_from(const Part& part, Spot p) {
    const Spot arm = minus(p, part.origin);
    if (part.onward == 0 && part.radius > 0) return length(arm);
    return std::max(std::abs(cross(part.dir, arm)), std::abs(cross(part.next, arm)));
}

double side_of(const Part& part, Spot p) {
    if (part.onward == 0) return cross(part.dir, part.next) > 0 ? -1 : 1;
    return cross(part.dir, minus(p, part.origin)) * part.onward < 0 ? -1 : 1;
}

Hit nearest(const Outline& o, std::size_t link, Spot p) {
    Hit best{NOWHERE, 0, 0, 0, 1, link};
    for (const Part& part : o.links[link].parts) {
        const double d = distance_to(part, p);
        if (d >= best.distance) continue;
        const double walked = part.along_from + part.onward * dot(minus(p, part.origin), part.dir);
        best = {d, std::clamp(walked, part.along_from, part.along_to), walked, away_from(part, p), side_of(part, p), link};
    }
    return best;
}

std::vector<Hit> layers(const Outline& o, Spot p, bool each) {
    std::vector<Hit> found;
    bool chained = false, first_open = false;
    for (std::size_t i = 0; i < o.links.size(); ++i) {
        const Hit hit = nearest(o, i, p);
        const bool covers = hit.distance < 0.5;
        if (covers && i == 0) first_open = true;
        if (covers && chained && !each) {
            if (hit.distance < found.back().distance) found.back() = hit;
        } else if (covers) {
            found.push_back(hit);
        }
        chained = covers && o.links[i].joined;
    }
    if (chained && first_open && found.size() > 1 && !each) {
        if (found.back().distance < found.front().distance) found.front() = found.back();
        found.pop_back();
    }
    std::ranges::sort(found, {}, &Hit::link);
    return found;
}

double cover_of(const Ribbon& r, const Outline& o, const Hit& hit, Rule rule) {
    const bool soft = r.style.soft && rule != Rule::HardEdge;
    double cover = soft ? std::clamp(0.5 - hit.distance, 0.0, 1.0) : (hit.distance < 0 ? 1.0 : 0.0);
    cover = dashed(r, o, hit, cover, rule);
    if (rule != Rule::NoThinFade) cover *= std::min(raw_half(r, o, hit.along, rule) * 2, 1.0);
    return cover * o.fade;
}

double level_of(const Ribbon& r, const Outline& o, const Hit& hit) {
    const double dash = r.style.dash.gap > 0 ? o.dash_level : 1;
    return dash * std::min(raw_half(r, o, hit.along, Rule::Right) * 2, 1.0) * o.fade;
}

Color shade(const Ribbon& r, const Outline& o, const Hit& hit, Spot p, Rule rule) {
    const auto paint = rule == Rule::EncodedGradient ? field_golden::Rule::EncodedGradient : field_golden::Rule::Right;
    const bool rolled = r.style.texture.along_path && rule != Rule::FlatTexture;
    Color c = rolled ? textured(r, o, hit, rule)
                     : field_golden::painted(r.style.fill, times(p, 1 / double{r.place.scale}), paint);
    if (rule != Rule::NoTint) {
        const Color by = tint(r, o, hit.along);
        c = {{c.c[0] * by.c[0], c.c[1] * by.c[1], c.c[2] * by.c[2]}, c.a * by.a};
    }
    return field_golden::scaled(c, cover_of(r, o, hit, rule));
}

std::vector<Hit> seen_once(const Ribbon& r, const Outline& o, std::vector<Hit> hits, Spot p, Rule rule) {
    if (!r.style.once || rule == Rule::LayeredOnce) return hits;
    std::erase_if(hits, [&](const Hit& hit) { return shade(r, o, hit, p, rule).a <= 0; });
    if (hits.empty()) return hits;
    if (rule == Rule::LastOnce) std::ranges::reverse(hits);
    const auto full = std::ranges::find_if(hits, [&](const Hit& hit) { return cover_of(r, o, hit, rule) >= 0.996 * level_of(r, o, hit); });
    return {full == hits.end() || rule == Rule::TouchedOnce ? hits.front() : *full};
}

struct Pixel {
    uint8_t c[4] = {};
};

Pixel pixel(const Ribbon& r, const Outline& o, double x, double y, Rule rule, bool srgb) {
    Pixel out;
    std::copy(std::begin(field_golden::CLEAR), std::end(field_golden::CLEAR), out.c);
    const Spot arm{x - double{r.place.at.x}, y - double{r.place.at.y}};
    const Spot dir{double{r.place.dir.x}, double{r.place.dir.y} * (rule == Rule::MirroredTurn ? -1 : 1)};
    const Spot p{dot(arm, dir), dot(arm, normal(dir))};
    for (const Hit& hit : seen_once(r, o, layers(o, p, rule == Rule::EachPiece), p, rule))
        field_golden::blend(out.c, shade(r, o, hit, p, rule), srgb);
    return out;
}

bool steady(const Ribbon& r, const Outline& o, double x, double y, const Pixel& here, bool srgb) {
    constexpr Spot SHIFTS[] = {{SHIFT, 0}, {-SHIFT, 0}, {0, SHIFT}, {0, -SHIFT}};
    return std::ranges::all_of(SHIFTS, [&](Spot s) {
        const Pixel moved = pixel(r, o, x + s.x, y + s.y, Rule::Right, srgb);
        for (int c = 0; c < 4; ++c)
            if (std::abs(int{moved.c[c]} - int{here.c[c]}) > JUMP) return false;
        return true;
    });
}

} // namespace

Reference reference(const std::vector<Ribbon>& ribbons, Rule rule, bool srgb) {
    Reference out{std::vector<uint8_t>(std::size_t{W} * H * 4), std::vector<uint8_t>(std::size_t{W} * H, 1)};
    for (std::size_t i = 0; i < ribbons.size(); ++i) {
        const Outline o = outline(ribbons[i], rule);
        const std::size_t left = i % COLUMNS * CELL, top = i / COLUMNS * CELL;
        for (std::size_t y = top; y < top + CELL; ++y) {
            for (std::size_t x = left; x < left + CELL; ++x) {
                const double px = static_cast<double>(x) + 0.5, py = static_cast<double>(y) + 0.5;
                const Pixel here = pixel(ribbons[i], o, px, py, rule, srgb);
                std::copy(std::begin(here.c), std::end(here.c), &out.px[(y * W + x) * 4]);
                if (rule == Rule::Right && !steady(ribbons[i], o, px, py, here, srgb)) out.certain[y * W + x] = 0;
            }
        }
    }
    return out;
}

} // namespace ribbon_golden
