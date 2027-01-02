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

void refused(const std::string& text, const std::string& want) {
    std::vector<ShapeSrc> out;
    std::vector<RecipeSrc> recipes;
    std::vector<RibbonSrc> ribbons;
    std::string error;
    const bool ok = import_shapes("art/a.shape", text, out, recipes, ribbons, error);
    check(!ok && error == want, "wanted '" + want + "', got '" + (ok ? "a bake" : error) + "'");
}

void drawn(const std::string& d, const std::string& want) {
    refused("scale|1|1\nshape|a|nonzero\n path | " + d + "\n", "art/a.shape:3:" + want);
}

void paths() {
    const std::string known = "; the known ones are M L H V C Q Z";
    drawn("", "9: the path is empty");
    drawn("L 1 1", "9: the path must start with M");
    drawn("M 0 0 l 5 5 Z", "15: relative command 'l' is not supported, use absolute coordinates" + known);
    drawn("M 0 0 A 5 5 Z", "15: path command 'A' is not supported" + known);
    drawn("M 0 0 L 5 5 5 0", "24: the last contour is not closed with Z");
    drawn("M 0 0 L 5 5 5 0 M 1 1 Z", "25: the contour before this M is not closed with Z");
    drawn("M 0 0 L 5 Z", "19: expected a number");
    drawn("M 0 0 L 5,,5 Z", "19: expected a number");
    drawn("M 0 0 L 5 5, L 0 5 Z", "22: expected a number");
    drawn("M 0 0, L 5 5 0 5 Z", "16: expected a number");
    drawn("M 0 0 H 5, Z", "20: expected a number");
    drawn("M 0 0 H 5 0 5,", "23: expected a number");
    drawn("M 0 0 L 5 5e Z", "19: this is not a number");
    drawn("M 0 0 L 5 40000 Z", "19: coordinates run from -32767 to 32767");
    drawn("M 0 0 Z", "15: Z closes nothing");
    drawn("M 0 0", "9: the path draws no contour");
    drawn("M 0 0 L 5 0 9 0 Z", " shape 'a': the contour encloses no area at (0.000, 0.000)");
    refused("scale|1|1\nshape|a|nonzero\npath|M 3 -4.5 L 3 -4.5 3 -4.5 Z\n",
            "art/a.shape:2: shape 'a': every point of the shape is the same at (3.000, -4.500)");
}

void records() {
    refused("", "art/a.shape:0: the file declares no shape, ribbon or recipe");
    refused("shape|a|nonzero\n", "art/a.shape:1: scale|<smallest>|<largest> must come before the first shape");
    refused("scale|2|1\n", "art/a.shape:1: scale takes two positive numbers, the smallest first");
    refused("scale|0|1\n", "art/a.shape:1: scale takes two positive numbers, the smallest first");
    refused("scale|32768|32768\n", "art/a.shape:1: scale takes plain decimals up to 32767, without an exponent");
    refused("scale|2e-05|1\n", "art/a.shape:1: scale takes plain decimals up to 32767, without an exponent");
    refused("scale|1|1\nscale|1|1\n", "art/a.shape:2: the scale is already set");
    refused("scale|1|1\npath|M 0 0 Z\n", "art/a.shape:2: path belongs to a shape or a ribbon, declare one above it");
    refused("scale|1|1\nshape|a|odd\n", "art/a.shape:2: fill rule 'odd' is not known, use evenodd or nonzero");
    refused("scale|1|1\nshape|a b|evenodd\n",
            "art/a.shape:2: shape name 'a b' must be letters, digits, '_', '-' or '.'");
    refused("scale|1|1\nshape|a|evenodd\n\nshape|b|evenodd\n", "art/a.shape:2: shape 'a' has no path");
    refused("scale|1|1\nshape|a|evenodd\n", "art/a.shape:2: shape 'a' has no path");
    refused("scale|1|1\nshape|a|evenodd\npath|M0 0H1V1Z\nshape|a|evenodd\n",
            "art/a.shape:4: shape 'a' is already declared on line 2");
    refused("scale|1|1\nfill|red\n", "art/a.shape:2: unknown record 'fill'; the known ones are scale, shape, ribbon, "
            "path, stroke, recipe, material, edge, width, join, cap, profile, pattern, overlap");
    refused("scale|1|64\nshape|a|evenodd\npath|M0 0H65V1H0Z\n",
            "art/a.shape:2: shape 'a': the shape is over 4096 pixels a side at its largest scale at (65.000, 1.000)");
    refused("scale|1|1\nshape|a|evenodd\npath|M0 0H9V9H0Z M0 0H9V9H0Z\n",
            "art/a.shape:2: shape 'a': the fill rule leaves nothing to fill at (0.000, 0.000)");
}

} // namespace

int main() {
    paths();
    records();
    std::printf("graphics-shape-import-refusal: %s - %d cases\n", failures == 0 ? "PASS" : "FAIL", cases);
    return failures == 0 ? 0 : 1;
}
