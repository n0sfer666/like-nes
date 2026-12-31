#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

#include "shape_draw_probe.hpp"

using namespace framework::graphics;
using namespace shape_probe;

namespace {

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

void crowds() {
    std::string path;
    for (int i = 0; i < 900; ++i) {
        const int c = i % 30, r = i / 30;
        const auto x = [&](int whole, const char* rest) { return std::to_string(c * 26 + whole) + rest + " "; };
        const auto y = [&](int whole, const char* rest) { return std::to_string(r * 26 + whole) + rest + " "; };
        path += "M" + x(0, ".125") + y(0, "") + "L" + x(19, ".875") + y(0, "") + x(20, "") + y(0, ".125") + x(20, "") +
                y(19, ".875") + x(19, ".875") + y(20, "") + x(0, ".125") + y(20, "") + x(0, "") + y(19, ".875") + x(0, "") +
                y(0, ".125") + "Z ";
    }
    const ShapeSrc crowd = drawn("crowd", "nonzero", path, 900 * 399.96875, "1|2");
    check(crowd.vertices.size() == 43200, "corners added for the rim do not push a shape over the limit");
}

} // namespace

int main() {
    holes();
    slivers();
    rims();
    pens();
    crowds();
    std::printf("graphics-shape-outline: %s - %d cases\n", failures == 0 ? "PASS" : "FAIL", cases);
    return failures == 0 ? 0 : 1;
}
