#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

#include "shape_import.hpp"

using namespace framework::graphics;

namespace {

int failures = 0;
int cases = 0;

void check(bool ok, const std::string& what) {
    ++cases;
    if (ok) return;
    std::printf("  FAIL: %s\n", what.c_str());
    ++failures;
}

RibbonSrc drawn(const std::string& text) {
    std::vector<ShapeSrc> shapes;
    std::vector<RecipeSrc> recipes;
    std::vector<RibbonSrc> ribbons;
    std::string error;
    if (import_shapes("a.shape", text, shapes, recipes, ribbons, error) && ribbons.size() == 1) return ribbons[0];
    check(false, "one line: " + error);
    return {};
}

void places() {
    const RibbonSrc back = drawn("scale|1|1\nribbon|a|r\npath|M0 0H8V8L0 0\n");
    check(back.lines.size() == 1 && back.lines[0].closed == 0 && back.points.size() == 4 && back.points[3].x == 0,
          "an open line may come back to its start");
    const RibbonSrc thin = drawn("scale|1|4\nshape|a|evenodd\nstroke|r\npath|M0 0H1000V0.02Z\n");
    check(thin.lines.size() == 1 && thin.points.size() == 3, "a sliver keeps its three corners");
}

std::string circle(double x) {
    char path[256];
    std::snprintf(path, sizeof(path),
                  "M%.3f 50C%.3f 22.386 %.3f 0 %.3f 0C%.3f 0 %.3f 22.386 %.3f 50"
                  "C%.3f 77.614 %.3f 100 %.3f 100C%.3f 100 %.3f 77.614 %.3f 50Z",
                  x - 50, x - 50, x - 27.614, x, x + 27.614, x + 50, x + 50, x + 50, x + 27.614, x, x - 27.614, x - 50, x - 50);
    return path;
}

void rounds() {
    double worst = 0;
    std::size_t dropped = 0;
    for (int step = 0; step < 40; ++step) {
        const double x = 20 + step * 1.7;
        const RibbonSrc pair = drawn("scale|1|4\nshape|a|nonzero\nstroke|r\npath|" + circle(0) + circle(x) + "\n");
        dropped += pair.points_drawn - pair.points.size();
        for (std::size_t i = 0; i < pair.points.size(); ++i) {
            const RibbonDot a = pair.points[i], b = pair.points[(i + 1) % pair.points.size()];
            const double mx = (a.x + b.x) / 2.0, my = (a.y + b.y) / 2.0 - 50;
            worst = std::max(worst, std::min(std::abs(50 - std::hypot(mx, my)), std::abs(50 - std::hypot(mx - x, my))));
        }
    }
    std::printf("  two circles: %zu points dropped, %.4f units off\n", dropped, worst);
    check(worst <= 0.1 / 4 + 0.014, "the stroke of two circles stays on them");
    check(dropped != 0, "a stroke drops the short sides left by a crossing");
}

} // namespace

int main() {
    places();
    rounds();
    std::printf("graphics-ribbon-line: %s - %d cases\n", failures == 0 ? "PASS" : "FAIL", cases);
    return failures == 0 ? 0 : 1;
}
