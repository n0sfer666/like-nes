#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

#include "shape_import.hpp"
#include "shape_mesh_probe.hpp"

using namespace framework::graphics;
using namespace shape_probe;

namespace {

int failures = 0;
int cases = 0;

void check(bool ok, const std::string& what) {
    ++cases;
    if (ok) return;
    std::printf("  FAIL: %s\n", what.c_str());
    ++failures;
}

ShapeSrc drawn(const std::string& name, const std::string& rule, const std::string& path, double area,
               const std::string& scale = "0.5|4") {
    std::vector<ShapeSrc> out;
    std::string error;
    const std::string text = "scale|" + scale + "\nshape|" + name + "|" + rule + "\npath|" + path + "\n";
    if (!import_shapes("a.shape", text, out, error) || out.size() != 1) {
        check(false, name + ": " + error);
        return {};
    }
    const Mesh m(out[0]);
    double sum = 0;
    for (std::size_t t = 0; t < out[0].indices.size(); t += 3)
        sum += turn(Mesh::spot(m.at(t)), Mesh::spot(m.at(t + 1)), Mesh::spot(m.at(t + 2))) / 2;
    std::vector<Side> border = m.border;
    std::ranges::sort(border);
    check(m.upright && border == m.strips(), name + ": the triangles meet edge to edge");
    check(std::abs(sum - area) < 0.01, name + ": area " + std::to_string(sum) + ", wanted " + std::to_string(area));
    return out[0];
}

bool inner(const ShapeSrc& s, float x, float y) {
    return std::ranges::any_of(s.vertices, [&](const ShapeVertex& v) {
        return v.depth > 0 && std::abs(v.x - x) < 0.01f && std::abs(v.y - y) < 0.01f;
    });
}

void holes() {
    drawn("behind", "evenodd", "M0 0H200V200H52L49 90 46 200H0Z M40 50H50V60H40Z M20 65H49.875V85H20Z",
          40000 - 330 - 100 - 597.5);
    drawn("pocket", "evenodd", "M0 0H200V200H0Z M50 50H150V150H50V140H140V60H50Z M60 90H80V110H60Z",
          40000 - 2800 - 400);
    drawn("shared", "evenodd", "M0 0H60.05V100H0Z M60 50L30 30V49.99Z M60 50H30V70Z", 6005 - 299.85 - 300, "1|1");
}

void slivers() {
    drawn("twins", "nonzero", "M100 40L0 100L80 80Z M100.02 40.02L-0.04 100.01L79.98 79.96Z", 1400.469, "1|1");
}

void rims() {
    const ShapeSrc touching = drawn("touching", "nonzero", "M0 0H20V20H0Z M10 0L5 -8H15Z", 440);
    check(inner(touching, 1, 1) && inner(touching, 19, 1), "a point touching a side leaves the corners their rim");
    const ShapeSrc within = drawn("within", "evenodd", "M0 0H20V20H0Z M10 0L5 8H15Z", 360);
    check(inner(within, 1, 1) && inner(within, 19, 1), "a hole touching a side leaves the corners their rim");
    const ShapeSrc speck = drawn("speck", "nonzero", "M0 10V-0.02L-0.02 0H10V10Z", 100);
    check(speck.min_x == 0 && speck.min_y == 0, "a loop smaller than the tolerance squared goes");
}

void pens() {
    drawn("exponents", "nonzero", "M1e1 0H200e-1V.5E+1H10Z", 50);
    const ShapeSrc again = drawn("again", "nonzero", "M10 10H20V20Z V30H5Z", 100);
    check(again.min_x == 5 && again.max_y == 30, "after Z the pen stands at the start of the contour");
}

} // namespace

int main() {
    holes();
    slivers();
    rims();
    pens();
    std::printf("graphics-shape-outline: %s - %d cases\n", failures == 0 ? "PASS" : "FAIL", cases);
    return failures == 0 ? 0 : 1;
}
