#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <string>

#include "shape_draw_probe.hpp"

using namespace framework::graphics;
using namespace shape_probe;

namespace {

void halves(const std::string& name, const std::string& path, double area, float half, float slack = 0.002f) {
    const ShapeSrc s = drawn(name, "nonzero", path, area, "0.5|8");
    const bool even = std::ranges::all_of(s.vertices, [&](const ShapeVertex& v) { return std::abs(v.thick - half) < slack; });
    check(even && !s.vertices.empty(), name + ": thick is the radius of the circle between the sides");
}

struct Range {
    float low = 1e9f;
    float high = 0;
};

Range thick_at(const ShapeSrc& s, float x, float y) {
    Range out;
    for (const ShapeVertex& v : s.vertices) {
        if (std::abs(v.x - x) > 0.001f || std::abs(v.y - y) > 0.001f) continue;
        out = {std::min(out.low, v.thick), std::max(out.high, v.thick)};
    }
    return out;
}

void thickness() {
    halves("bar", "M-18 -0.2H18V0.2H-18Z", 14.4, 0.2f);
    halves("square", "M0 0H8V8H0Z", 64, 4);
    halves("triangle", "M0 0H8V6Z", 24, 2, 0.13f);
    halves("capsule", "M-6 -0.1H6C6.055 -0.1 6.1 -0.055 6.1 0C6.1 0.055 6.055 0.1 6 0.1H-6C-6.055 0.1 -6.1 0.055 "
                      "-6.1 0C-6.1 -0.055 -6.055 -0.1 -6 -0.1Z", 2.431, 0.1f, 0.006f);
    halves("rounded", "M0.1 0H7.9Q8 0 8 0.1V7.9Q8 8 7.9 8H0.1Q0 8 0 7.9V0.1Q0 0 0.1 0Z", 63.987, 4, 0.1f);

    const Range tip = thick_at(drawn("beside", "nonzero", "M0 0L8 -3V3Z M1 -1L-7 -4V-1Z", 36), 0, 0);
    check(std::abs(tip.high - 2.079f) < 0.08f, "a corner beside the point does not make it thinner");
    const Range notch = thick_at(drawn("bent", "nonzero", "M0 0H10V1H1V10H0Z", 19), 1, 1);
    check(std::abs(notch.low - 0.5f) < 0.002f && std::abs(notch.high - 0.5f) < 0.002f,
          "a notch is as thick as the arms it joins");
    const ShapeSrc dumbbell = drawn("dumbbell", "nonzero", "M-30 -10H-18L-17 -0.2H17L18 -10H30V10H18V0.2H-18V10H-30Z",
                                    504.2, "0.5|8");
    for (const float side : {-1.0f, 1.0f}) {
        const Range neck = thick_at(dumbbell, side < 0 ? 17.0f : 18.0f, 0.2f * side);
        check(std::abs(neck.low - 0.2f) < 0.002f && neck.high > 5, "a neck is thin and the block it leaves is not");
    }
    check(inner(dumbbell, 17, -0.0125f) && inner(dumbbell, 18, 0.0125f), "the rim of a neck reaches its middle");
    const ShapeSrc stub = drawn("stub", "nonzero", "M0 0H10V4.8H11V5.2H10V10H0Z", 100.4);
    for (const float y : {4.8f, 5.2f})
        check(std::abs(thick_at(stub, 11, y).high - 0.2f) < 0.002f, "a stub does not borrow from the block behind it");
    check(thick_at(drawn("needle", "nonzero", "M0 0L40 -1V1Z", 40), 0, 0).high < 0.01f, "a needle thins to nothing");
    const Range blunt = thick_at(drawn("wedge", "nonzero", "M0 0H10V1L0 6Z", 35), 10, 0);
    check(blunt.low == blunt.high, "both sides of an outward corner are equally thick");
    for (const float x : {-17.0f, -18.0f, 17.0f, 18.0f})
        check(std::abs(thick_at(dumbbell, x, std::abs(x) > 17.5f ? 0.2f : -0.2f).low - 0.2f) < 0.002f,
              "a slanted shoulder leaves the neck thin");
    const ShapeSrc sickle = drawn("sickle", "nonzero", "M0 -10Q5 0 0 10Q4 0 0 -10Z", 6.667, "0.5|8");
    check(thick_at(sickle, 0, -10).high < 0.3f, "the point of a sickle is no thicker than its middle");
}

float widest_near(const ShapeSrc& s, float low, float high) {
    float out = 0;
    for (const ShapeVertex& v : s.vertices)
        if (v.x > low && v.x < high) out = std::max(out, v.thick);
    return out;
}

float drawn_at(const ShapeSrc& s, Spot p) {
    const Mesh m(s);
    double most = 0;
    for (std::size_t t = 0; t < s.indices.size(); t += 3) {
        const Spot a = Mesh::spot(m.at(t)), b = Mesh::spot(m.at(t + 1)), c = Mesh::spot(m.at(t + 2));
        const double u = turn(b, c, p), v = turn(c, a, p), w = turn(a, b, p);
        if (u < 0 || v < 0 || w < 0 || u + v + w <= 0) continue;
        most = std::max(most, (u * double{m.at(t).thick} + v * double{m.at(t + 1).thick} +
                               w * double{m.at(t + 2).thick}) / (u + v + w));
    }
    return static_cast<float>(most);
}

void thinning() {
    for (const float half : {0.05f, 0.1f, 0.2f}) {
        const std::string h = std::to_string(half);
        const ShapeSrc hair = drawn("hair", "nonzero", "M0 0L40 -" + h + "V" + h + "Z", double{half} * 40, "0.5|8");
        check(widest_near(hair, -1, 41) <= half + 0.01f, "a hair is not thicker than its root");
    }
    const ShapeSrc channel = drawn("channel", "nonzero", "M0 0H50V10H40V0.8H10V10H0Z", 224, "0.5|8");
    check(widest_near(channel, 12, 38) < 0.45f && widest_near(channel, 12, 38) > 0, "a long side knows its thin middle");
    check(widest_near(channel, -1, 1) > 4, "and its thick ends");
    float heaviest = 0;
    for (int i = 0; i < 400; ++i) heaviest = std::max(heaviest, drawn_at(channel, {15.03 + i * 0.05, 0.31}));
    check(heaviest < 0.5f, "no triangle drags the thick end along the thin middle");
    const ShapeSrc bottle = drawn("bottle", "nonzero", "M-20 -0.1H0L20 -5.6H40V5.6H20L0 0.1H-20Z", 342, "0.5|8");
    for (const float side : {-1.0f, 1.0f}) {
        float filled = 0;
        for (std::size_t i = bottle.rim_index_count; i < bottle.indices.size(); ++i) {
            const ShapeVertex& v = bottle.vertices[bottle.indices[i]];
            if (std::abs(v.x) < 0.1f && v.y * side > 0) filled = std::max(filled, v.thick);
        }
        check(filled > 0.15f, "the body behind a gentle shoulder is filled as thick");
    }
    float rim = 1e9f;
    for (std::size_t i = 0; i < bottle.rim_index_count; ++i) {
        const ShapeVertex& v = bottle.vertices[bottle.indices[i]];
        if (std::abs(v.x) < 0.02f && v.depth > 0) rim = std::min(rim, v.thick);
    }
    check(rim < 0.12f, "and its rim starts as thin as the neck");
    const ShapeSrc plain = drawn("plain", "nonzero", "M0 0H20V20H0Z", 400, "0.5|8");
    check(std::ranges::none_of(plain.vertices, [](const ShapeVertex& v) { return v.x > 2 && v.x < 18; }),
          "an even side gets no extra corners");
    const ShapeSrc deep = drawn("deep", "nonzero", "M0 0H100V60H80V8H20V60H0Z", 2880, "0.5|8");
    check(std::ranges::none_of(deep.vertices, [](const ShapeVertex& v) { return v.y == 0 && v.x > 3 && v.x < 97; }),
          "a middle thicker than a pixel gets no extra corners");
    const double a = 0.3, c = std::cos(a), z = std::sin(a);
    std::string leaning;
    for (const Spot& p : {Spot{0, 0}, Spot{40, -1}, Spot{40, 1}})
        leaning += (leaning.empty() ? "M" : "L") + std::to_string(p.first * c - p.second * z) + " " +
                   std::to_string(p.first * z + p.second * c);
    check(thick_at(drawn("leaning", "nonzero", leaning + "Z", 40), 0, 0).high < 0.01f, "a turned needle thins to nothing");
}

void blunt_points() {
    for (const int rise : {4, 5}) {
        const std::string n = std::to_string(rise);
        const ShapeSrc s = drawn("blunt", "nonzero", "M0 0L16 -" + n + "V" + n + ".2L0 0.2Z", 16 * rise + 3.2, "0.5|8");
        check(thick_at(s, 0, 0).high < 0.3f && thick_at(s, 0, 0.2f).high < 0.3f, "a blunt point is thin at its end");
        check(widest_near(s, 15, 17) > 3, "and the body behind it is not");
    }
    const ShapeSrc broad = drawn("broad", "nonzero", "M0 0L16 -10V10.2L0 0.2Z", 163.2, "0.5|8");
    check(std::ranges::any_of(broad.vertices, [](const ShapeVertex& v) { return std::abs(v.depth - 1) < 0.01f && v.x < 5; }),
          "a broad blunt point gets its whole rim back where there is room");
    const ShapeSrc worn = drawn("worn", "nonzero", "M0.1 0H19.9L20 0.1V19.9L19.9 20H0.1L0 19.9V0.1Z", 399.98, "0.5|8");
    check(thick_at(worn, 0.1f, 0).low > 9, "a worn corner is as thick as the body");
    const auto deep = [](const ShapeSrc& s, float depth, float low, float high) {
        return std::ranges::any_of(s.vertices, [&](const ShapeVertex& v) {
            return std::abs(v.y - depth) < 0.01f && std::abs(v.depth - depth) < 0.01f && v.x > low && v.x < high;
        });
    };
    check(deep(worn, 1, 1, 5) && deep(worn, 1, 15, 19), "a worn corner does not squeeze the rim along its sides");
    const ShapeSrc soft = drawn("soft", "nonzero", "M1 0H19Q20 0 20 1V19Q20 20 19 20H1Q0 20 0 19V1Q0 0 1 0Z", 399.317,
                                "0.5|8");
    check(deep(soft, 1, 1.99f, 5) && !deep(soft, 1, 1.01f, 1.99f), "the whole rim comes back no closer than its own width");
    const ShapeSrc strip = drawn("strip", "nonzero", "M0.02 0H39.98L40 0.02V1.58L39.98 1.6H0.02L0 1.58V0.02Z", 63.9992,
                                 "0.5|8");
    check(deep(strip, 0.75f, 0.7f, 10) && deep(strip, 0.75f, 30, 39.3f),
          "nor in a strip that never has room for a whole rim");
    const ShapeSrc wedge = drawn("wedge", "nonzero",
                                 "M-0.6732 -0.33565L17.7847 -48.33063L24.82574 -44.8201L0.6732 0.33565Z", 239.8736, "0.5|8");
    check(std::ranges::count_if(wedge.vertices, [](const ShapeVertex& v) { return v.y < -43 && v.depth > 0.99f; }) >= 4,
          "a corner added near the tip leaves the far end its whole rim");
    const ShapeSrc thorn = drawn("thorn", "nonzero",
                                 "M.896 1.723L.461 2.013L-.059 1.958L-20.038 -6.127L-20.081 -6.157L-20.032 -6.176"
                                 "L11.018 -10.445L11.126 -10.443L11.152 -10.396L11.096 -10.303Z",
                                 175.339, "0.5|8");
    check(std::ranges::none_of(thorn.vertices, [](const ShapeVertex& v) {
              return v.x > -17 && v.x < -3 && v.depth > 0 && v.depth < 0.9f;
          }),
          "a corner added on a short side takes no more rim than fits there");
}

} // namespace

int main() {
    thickness();
    blunt_points();
    thinning();
    std::printf("graphics-shape-thick: %s - %d cases\n", failures == 0 ? "PASS" : "FAIL", cases);
    return failures == 0 ? 0 : 1;
}
