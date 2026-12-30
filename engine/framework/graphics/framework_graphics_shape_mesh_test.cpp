#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

#include "shape_mesh_probe.hpp"
#include "shape_read.hpp"

using namespace framework::graphics;
using namespace shape_probe;

namespace {

int failures = 0;
int cases = 0;

void check(bool ok, const std::string& what) {
    ++cases;
    if (ok) return;
    if (++failures <= 20) std::printf("  FAIL: %s\n", what.c_str());
}

struct Lcg {
    uint64_t state;
    uint32_t next(uint32_t below) {
        state = state * 6364136223846793005ull + 1442695040888963407ull;
        return static_cast<uint32_t>(state >> 33) % below;
    }
};

struct Totals {
    uint32_t meshes = 0, refused = 0, probes = 0, rims = 0, off = 0, flat = 0;
    double worst = 0;
};

void judge_depth(const Mesh& m, const std::string& name, Totals& sum) {
    const uint32_t before = sum.rims;
    bool shallow = true;
    bool reach = true;
    for (const ShapeVertex& v : m.src.vertices) {
        const double out = std::hypot(v.out_x, v.out_y) / SHAPE_OUT_ONE;
        reach = reach && (!Mesh::outer(v) || (out > 0.99 && out < 4.01));
    }
    check(reach, name + ": an outer vertex moves by one to four steps");
    for (std::size_t i = 0; i < m.src.rim_index_count; ++i) {
        const ShapeVertex& v = m.at(i);
        if (v.depth <= 0) continue;
        double real = 1e9;
        for (const Side& s : m.border) real = std::min(real, away(s, Mesh::spot(v)));
        ++sum.rims;
        shallow = shallow && v.depth <= v.thick;
        const double error = std::abs(real - double{v.depth});
        sum.worst = std::max(sum.worst, error);
        if (error > 0.05) ++sum.off;
    }
    check(shallow, name + ": the rim is no deeper than the shape is thick");
    if (sum.rims == before) ++sum.flat;
}

struct Plan {
    std::string name;
    uint32_t steps = 0;
    int count = 0;
    uint32_t contours = 4;
    uint32_t points = 9;
    uint32_t jitter = 0;
    int64_t largest = 4;
};

void judge(const Sketch& s, const Plan& plan, Lcg& rng, const std::string& name, Totals& sum) {
    ShapeSrc out;
    ol::Fault fault;
    if (!ol::bake_outline(s.shape, {65536, plan.largest * 65536}, out, fault)) {
        ++sum.refused;
        check(fault.message == "the fill rule leaves nothing to fill" || fault.message == "the contour encloses no area" || fault.message == "every point of the shape is the same",
              name + " refused: " + fault.message);
        return;
    }
    ++sum.meshes;
    std::vector<uint8_t> section;
    std::string error;
    ShapeTable table;
    check(bake_shapes({&out, 1}, section, error) && table.open(section.data(), section.size()),
          name + ": the reader takes the baked shape " + error);
    const Mesh m(out);
    check(m.fits(), name + ": no circle inside is wider than the shape");
    check(m.upright, name + ": every solid triangle faces the same way");
    std::vector<Side> border = m.border;
    std::ranges::sort(border);
    check(border == m.strips(), name + ": open edges are exactly the edges that carry an outer strip");
    for (int i = 0; i < 40; ++i) {
        const Spot p{rng.next(100 * 4096) / 4096.0 + 1.0 / 16384, rng.next(100 * 4096) / 4096.0 + 1.0 / 32768};
        if (s.nearest(p) * static_cast<double>(plan.largest) < 0.24) continue;
        ++sum.probes;
        check(m.covers(p) == (s.filled(p) ? 1 : 0), name + ": a point is covered once where the rule fills it");
    }
    judge_depth(m, name, sum);
}

ol::Pt spot(Lcg& rng, const Plan& plan) {
    const int64_t cell = 100 * 65536 / static_cast<int64_t>(plan.steps);
    ol::Pt at{static_cast<int64_t>(rng.next(plan.steps + 1)) * cell, static_cast<int64_t>(rng.next(plan.steps + 1)) * cell};
    if (plan.jitter == 0) return at;
    at.x += static_cast<int64_t>(rng.next(2 * plan.jitter + 1)) - static_cast<int64_t>(plan.jitter);
    at.y += static_cast<int64_t>(rng.next(2 * plan.jitter + 1)) - static_cast<int64_t>(plan.jitter);
    return at;
}

void random_shapes(const Plan& plan) {
    Lcg rng{plan.steps * 977ull + 5};
    Totals sum;
    for (int i = 0; i < plan.count; ++i) {
        Sketch s;
        s.shape.name = "random";
        s.shape.rule = i % 2 == 0 ? ol::Rule::EvenOdd : ol::Rule::NonZero;
        const uint32_t contours = 1 + rng.next(plan.contours);
        for (uint32_t c = 0; c < contours; ++c) {
            std::vector<ol::Pt> p(3 + rng.next(plan.points));
            for (ol::Pt& at : p) at = spot(rng, plan);
            s.contour(p);
        }
        judge(s, plan, rng, plan.name + " #" + std::to_string(i), sum);
    }
    const std::string& name = plan.name;
    std::printf("  %s: %u meshes, %u empty, %u probes, %u rim corners, %u off, %u flat, worst %.4f\n", name.c_str(), sum.meshes,
                sum.refused, sum.probes, sum.rims, sum.off, sum.flat, sum.worst);
    check(sum.off == 0 && sum.rims > 1000, name + ": every rim depth is the distance to the nearest edge");
    check(sum.meshes > static_cast<uint32_t>(plan.count) / 2, name + ": most random shapes bake");
    check(sum.flat * 100 <= sum.meshes, name + ": next to every shape keeps its rim");
}

} // namespace

int main() {
    random_shapes({"coarse grid", 6, 400});
    random_shapes({"medium grid", 100, 400});
    random_shapes({"fine grid", 65536, 400});
    random_shapes({"near twins", 6, 60, 6, 40, 20, 1});
    std::printf("graphics-shape-mesh: %s - %d cases\n", failures == 0 ? "PASS" : "FAIL", cases);
    return failures == 0 ? 0 : 1;
}
