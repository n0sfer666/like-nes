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
    std::vector<ShapeSrc> shapes;
    std::vector<RecipeSrc> recipes;
    std::vector<RibbonSrc> ribbons;
    std::string error;
    const bool ok = import_shapes("a.shape", text, shapes, recipes, ribbons, error);
    check(!ok && error == "a.shape:" + want, "wanted '" + want + "', got '" + (ok ? "a bake" : error) + "'");
}

void option(const std::string& records, const std::string& want) { refused("recipe|r|solid|ffffff\n" + records, want); }

void options() {
    const std::string stop = " is not <place from 0 to 1>,<share of the width>, then maybe a colour";
    option("width\n", "2: width takes 1 field: <units>");
    for (const char* bad : {"0", "-1", "wide", "32768", ""})
        option(std::string("width|") + bad + "\n", std::string("2: width '") + bad + "' is not a positive number up to 32767");
    option("width|1\nwidth|2\n", "3: width of recipe 'r' is already set");
    option("width|1\njoin|sharp\n", "3: join 'sharp' is not known, use miter, bevel or round");
    option("width|1\njoin\n", "3: join '' is not known, use miter, bevel or round");
    option("width|1\njoin|round|4\n", "3: join takes miter|<limit>, bevel or round");
    option("width|1\njoin|miter|0.5\n", "3: miter limit '0.5' is not a number from 1 to 32767");
    option("width|1\ncap|flat\n", "3: cap 'flat' is not known, use butt, square or round");
    option("width|1\ncap\n", "3: cap takes 1 field: butt, square or round");
    option("width|1\nprofile|visible\n",
           "3: profile takes visible or whole and 1 to 4 stops: profile|<visible or whole>|<place,share>|...");
    option("width|1\nprofile|visible|0,1|0,1|0,1|0,1|0,1\n",
           "3: profile takes visible or whole and 1 to 4 stops: profile|<visible or whole>|<place,share>|...");
    option("width|1\nprofile|shown|0,1\n", "3: profile 'shown' is not known, use visible or whole");
    for (const char* bad : {"0", "1.1,1", "-0.1,1", "0,-1", "0,1,", "x,1"}) {
        const std::string text = bad;
        const std::string why = text == "0,1," ? "colour '' is not rrggbb or rrggbbaa" : "stop '" + text + "'" + stop;
        option("width|1\nprofile|whole|" + text + "\n", "3: " + why);
    }
    option("width|1\nprofile|whole|0.5,1|0.4,1\n", "3: stop '0.4,1' lies before the one it follows");
    option("width|1\nprofile|whole|0,0|1,0\n", "3: every stop of the profile has no width");
    const std::string units = " is not a number from ";
    option("width|1\npattern\n", "3: pattern '' is not known, use dash or texture");
    option("width|1\npattern|dots|1\n", "3: pattern 'dots' is not known, use dash or texture");
    for (const char* few : {"pattern|dash|4", "pattern|dash|4|4|0|0"})
        option(std::string("width|1\n") + few + "\n",
               "3: pattern dash takes a dash, a gap and maybe a shift: pattern|dash|<units>|<units>|<units>");
    for (const char* bad : {"-1", "32768", "long", ""})
        option(std::string("width|1\npattern|dash|") + bad + "|4\n", std::string("3: dash '") + bad + "'" + units + "0 to 32767");
    for (const char* bad : {"0", "-1", "32768", ""})
        option(std::string("width|1\npattern|dash|4|") + bad + "\n",
               std::string("3: gap '") + bad + "' is not a positive number up to 32767");
    option("width|1\npattern|dash|4|4|far\n", "3: shift 'far'" + units + "-32767 to 32767");
    option("width|1\npattern|dash|4|4\npattern|dash|4|4\n", "4: pattern dash of recipe 'r' is already set");
    option("pattern|dash|4|4\n", "2: pattern of recipe 'r' needs a width: width|<units>");
    const std::string cloth = "recipe|r|texture|t|0,0,4,4|0,0,1,1|ffffff\n";
    for (const char* bad : {"0", "-1", "32768", "far", ""})
        refused(cloth + "width|1\npattern|texture|" + bad + "\n",
                std::string("3: repeat '") + bad + "' is not a positive number up to 32767");
    refused(cloth + "width|1\npattern|texture|4|4\n",
            "3: pattern texture takes maybe a repeat: pattern|texture|<units>");
    refused(cloth + "width|1\npattern|texture\npattern|texture|4\n", "4: pattern texture of recipe 'r' is already set");
    refused(cloth + "pattern|texture\n", "2: pattern of recipe 'r' needs a width: width|<units>");
    option("width|1\npattern|texture\n", "3: pattern texture of recipe 'r' needs the paint texture");
    option("width|1\noverlap\n", "3: overlap takes 1 field: once");
    option("width|1\noverlap|once|twice\n", "3: overlap takes 1 field: once");
    option("width|1\noverlap|twice\n", "3: overlap 'twice' is not known, use once");
    option("width|1\noverlap|once\noverlap|once\n", "4: overlap of recipe 'r' is already set");
    option("overlap|once\n", "2: overlap of recipe 'r' needs a width: width|<units>");
    const std::string dots = "1: a dash of recipe 'r' has no length and no cap, set cap round or square";
    option("width|1\npattern|dash|0|4\n", dots);
    option("width|1\npattern|dash|0|4\ncap|butt\nrecipe|s|solid|ffffff\n", dots);
    option("cap|round\njoin|round\n", "2: cap of recipe 'r' needs a width: width|<units>");
    option("join|round\nrecipe|s|solid|ffffff\nwidth|1\n", "2: join of recipe 'r' needs a width: width|<units>");
    refused("width|1\n", "1: width belongs to a recipe, declare one above it");
}

void records() {
    const std::string scale = "scale|1|1\n";
    refused("ribbon|a|r\n", "1: scale|<smallest>|<largest> must come before the first ribbon");
    refused(scale + "ribbon|a\n", "2: ribbon takes 2 fields: ribbon|<name>|<recipe>");
    refused(scale + "ribbon|a b|r\n", "2: ribbon name 'a b' must be letters, digits, '_', '-' or '.'");
    refused(scale + "ribbon|a|\n", "2: recipe name '' must be letters, digits, '_', '-' or '.'");
    refused(scale + "ribbon|a|r\n", "2: ribbon 'a' has no path");
    refused("scale|1|1\nribbon|a|r\npath|M0 0H1\nscale|1|1\n", "4: the scale is already set");
    refused(scale + "ribbon|a|r\npath|M0 0H1\nshape|a|evenodd\n", "4: ribbon 'a' is already declared on line 2");
    refused(scale + "shape|a|evenodd\npath|M0 0H1V1Z\nribbon|a|r\n", "4: shape 'a' is already declared on line 2");
    refused(scale + "stroke|r\n", "2: stroke belongs to a shape, declare one above it");
    refused(scale + "ribbon|a|r\nstroke|r\n", "3: stroke belongs to a shape, declare one above it");
    refused(scale + "shape|a|evenodd\nstroke|r\nstroke|r\n", "4: the stroke of shape 'a' is already set");
    refused(scale + "shape|a|evenodd\nstroke\n", "3: stroke takes 1 field: stroke|<recipe>");
    refused(scale + "shape|a|evenodd\nstroke|a b\n", "3: recipe name 'a b' must be letters, digits, '_', '-' or '.'");
    refused(scale + "ribbon|a|r\npath|M0 0\n", "3:6: the path draws no contour");
    refused(scale + "ribbon|a|r\npath|M0 0H5V5\npath|M1 2H1\n", "4: ribbon 'a': the line has no length at (1.000, 2.000)");
    refused(scale + "ribbon|a|r\npath|M0 0H100\npath|M0 0H0.01H0\n",
            "4: ribbon 'a': the line has no length at (0.000, 0.000)");
    refused(scale + "ribbon|a|r\npath|M1 2H1\n", "2: ribbon 'a': every point of the ribbon is the same at (1.000, 2.000)");
    refused(scale + "ribbon|a|r\npath|M0 0H5H9Z\n",
            "3: ribbon 'a': a closed line needs three points that do not lie on one line at (0.000, 0.000)");
    refused(scale + "ribbon|a|r\npath|M0 0H5000\n",
            "2: ribbon 'a': the ribbon is over 4096 pixels a side at its largest scale at (5000.000, 0.000)");
}

void limits() {
    std::string zigzag = "M0 0";
    for (uint32_t i = 1; i < 16000; ++i)
        zigzag += "L" + std::to_string(i / 20) + "." + std::to_string(1000 + i % 20 * 50).substr(1) + (i % 2 == 0 ? " 0" : " 9");
    refused("scale|1|1\nribbon|a|r\npath|" + zigzag + "\npath|" + zigzag + "\npath|" + zigzag + "\npath|" + zigzag +
                "\npath|" + zigzag + "\n",
            "7: ribbon 'a': the lines take more than 65536 points");
    refused("scale|1|1\nribbon|a|r\npath|M32000 0H32000.0005\n",
            "3: ribbon 'a': the line is shorter than a float can hold at this place at (32000.000, 0.000)");
}

void sources() {
    RecipeSrc pen, fill;
    pen.name = "pen";
    pen.ribbon.width = 1;
    pen.ribbon.miter = 4;
    fill.name = "fill";
    const std::vector<RecipeSrc> recipes{pen, fill};
    std::vector<uint8_t> out;
    std::string error;
    const auto spoil = [&](const std::string& want, auto change) {
        RibbonSrc r;
        r.name = "r";
        r.recipe = "pen";
        r.lines = {{2, 0}};
        r.points = {{0, 0}, {8, 0}};
        check(bake_ribbons({&r, 1}, out, error, recipes), "the sound ribbon bakes: " + error);
        change(r);
        check(!bake_ribbons({&r, 1}, out, error, recipes) && error == want && out.empty(), "wanted " + want + ", got " + error);
    };
    const std::string lines = "ribbon 'r' has lines the reader would refuse";
    spoil("ribbon name '' must be letters, digits, '_', '-' or '.'", [](RibbonSrc& r) { r.name.clear(); });
    spoil("ribbon 'r' names recipe 'nib', which no .shape file declares", [](RibbonSrc& r) { r.recipe = "nib"; });
    spoil("the stroke of shape 'r' names recipe 'fill', which has no width and fills only shapes", [](RibbonSrc& r) {
        r.recipe = "fill";
        r.stroke = true;
    });
    spoil("ribbon 'r' is thinner than a float can hold at this place",
          [](RibbonSrc& r) { r.points = {{0, 1e9f}, {8, 1e9f}}; });
    spoil(lines, [](RibbonSrc& r) { r.lines.clear(); });
    spoil(lines, [](RibbonSrc& r) { r.points.clear(); });
    spoil(lines, [](RibbonSrc& r) { r.lines[0].closed = 1; });
    spoil(lines, [](RibbonSrc& r) { r.points[1] = r.points[0]; });
    spoil(lines, [](RibbonSrc& r) {
        r.points.resize(MAX_RIBBON_POINTS + 1);
        r.lines[0].point_count = MAX_RIBBON_POINTS + 1;
    });
    check(!bake_ribbons({}, out, error, recipes) && error == "there are no ribbons to bake", "an empty table");
    ShapeSrc shape;
    shape.name = "s";
    shape.recipe = "pen";
    check(!bake_shapes({&shape, 1}, out, error, recipes) &&
              error == "shape 's' names recipe 'pen', which has a width and draws only ribbons and strokes",
          error);
    RibbonSrc twin;
    twin.name = "r";
    twin.recipe = "pen";
    twin.lines = {{2, 0}};
    twin.points = {{0, 0}, {8, 0}};
    const std::vector<RibbonSrc> twins{twin, twin};
    check(!bake_ribbons(twins, out, error, recipes) && error == "ribbon 'r' is declared twice", "twins: " + error);
}

} // namespace

int main() {
    options();
    records();
    limits();
    sources();
    std::printf("graphics-ribbon-refusal: %s - %d cases\n", failures == 0 ? "PASS" : "FAIL", cases);
    return failures == 0 ? 0 : 1;
}
