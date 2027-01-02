#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <utility>
#include <vector>

#include "hash_mix.hpp"
#include "recipe_read.hpp"
#include "ribbon_read.hpp"
#include "shape_import.hpp"
#include "shape_read.hpp"

using namespace framework::graphics;

namespace {

constexpr uint64_t GOLDEN = 0x8d3be80bfe779573;

int failures = 0;
int cases = 0;

void check(bool ok, const std::string& what) {
    ++cases;
    if (ok) return;
    std::printf("  FAIL: %s\n", what.c_str());
    ++failures;
}

const char* const BOOK = "scale|0.5|4\n"
                         "ribbon|rope|cord\n"
                         "path|M0 0C40 0 40 80 80 80\n"
                         "path|M10 10H30 M0 100H20V120Z\n"
                         "recipe|cord|gradient|0,0|806040|1,0|c0a080\n"
                         "cap|round\nprofile|whole|0,0.25|0.5,1.5,ffcc0080 | 1 , 0\nwidth|8\njoin|round\npattern|dash|6|4\noverlap|once\n"
                         "recipe|ink|solid|000000\nwidth|2.5\n"
                         "recipe|cut|solid|ffffff\njoin|miter|2\nwidth|1\nprofile|visible|0,1\npattern|dash|0| 2.5 |-4\ncap|square\n"
                         "recipe|flat|texture|planks|0,0,8,4|0,0,1,1|ffffff\njoin|bevel\nwidth|32767\npattern|texture\n"
                         "recipe|paint|solid|112233\n"
                         "shape|cross|nonzero\nstroke|ink\n"
                         "path|M0 10H30V20H0Z M10 0H20V30H10Z\n"
                         "shape|plate|evenodd\n"
                         "path|M0 0H40V40H0Z M10 10H30V30H10Z\n"
                         "stroke|cut\n"
                         "shape|plain|evenodd\npath|M0 0H8V8Z\n"
                         "recipe|bark|texture|planks|0,0,8,4|0,0,1,1|ffffff\npattern|texture| 12.5\npattern|dash|9|3\nwidth|6\n";

struct Baked {
    std::vector<ShapeSrc> shapes;
    std::vector<RecipeSrc> recipes;
    std::vector<RibbonSrc> ribbons;
    std::vector<uint8_t> shape_bytes, recipe_bytes, ribbon_bytes;
};

bool bake(Baked& out) {
    std::string error;
    const bool ok = import_shapes("a.shape", BOOK, out.shapes, out.recipes, out.ribbons, error) &&
                    bake_shapes(out.shapes, out.shape_bytes, error, out.recipes) &&
                    bake_recipes(out.recipes, out.recipe_bytes, error) &&
                    bake_ribbons(out.ribbons, out.ribbon_bytes, error, out.recipes);
    check(ok, "the book bakes: " + error);
    return ok;
}

std::vector<RibbonDot> line(const RibbonView& v, std::size_t index) {
    std::size_t first = 0;
    for (std::size_t i = 0; i < index; ++i) first += v.lines[i].point_count;
    const auto cut = v.points.subspan(first, v.lines[index].point_count);
    return {cut.begin(), cut.end()};
}

bool holds(std::vector<RibbonDot> got, std::vector<RibbonDot> want) {
    const auto place = [](const RibbonDot& p) { return std::pair(p.x, p.y); };
    std::ranges::sort(got, {}, place);
    std::ranges::sort(want, {}, place);
    return std::ranges::equal(got, want, {}, place, place);
}

void rope(const RibbonView& v) {
    if (v.row == nullptr || v.lines.size() != 3) return check(false, "the rope has three lines");
    check(v.lines[0].closed == 0 && v.lines[1].closed == 0 && v.lines[2].closed == 1, "Z closes a line, its absence does not");
    check(v.row->min_scale == 0.5f && v.row->max_scale == 4, "the scales reach the ribbon");
    check(v.row->min_x == -4 && v.row->min_y == -4 && v.row->max_x == 84 && v.row->max_y == 124,
          "the box holds the lines and half of the width");
    const std::vector<RibbonDot> bend = line(v, 0), bar = line(v, 1), corner = line(v, 2);
    check(bend.front().x == 0 && bend.front().y == 0 && bend.back().x == 80 && bend.back().y == 80, "the curve keeps its ends");
    double worst = 0;
    for (int i = 0; i <= 4000; ++i) {
        const double t = i / 4000.0, u = 1 - t;
        const double x = 120 * u * u * t + 120 * u * t * t + 80 * t * t * t, y = 240 * u * t * t + 80 * t * t * t;
        double near = 1e9;
        for (std::size_t k = 1; k < bend.size(); ++k) {
            const double ax = bend[k - 1].x, ay = bend[k - 1].y, dx = bend[k].x - ax, dy = bend[k].y - ay;
            const double s = std::clamp(((x - ax) * dx + (y - ay) * dy) / (dx * dx + dy * dy), 0.0, 1.0);
            near = std::min(near, std::hypot(x - ax - s * dx, y - ay - s * dy));
        }
        worst = std::max(worst, near);
    }
    check(worst <= 0.1 / 4 && bend.size() > 8 && bend.size() < 80,
          "the curve is within a tenth of a pixel: " + std::to_string(worst) + ", points " + std::to_string(bend.size()));
    check(bar.size() == 2 && bar[0].x == 10 && bar[1].x == 30, "a straight line is two points, first to last");
    check(holds(corner, {{0, 100}, {20, 100}, {20, 120}}), "a closed line does not repeat its start");
}

void strokes(const RibbonTable& t) {
    const RibbonView cross = t.find("cross"), plate = t.find("plate");
    if (cross.row == nullptr || plate.row == nullptr || cross.lines.size() != 1 || plate.lines.size() != 2)
        return check(false, "a stroke takes the name of its shape and its lines");
    check(cross.lines[0].closed == 1 && holds(line(cross, 0), {{0, 10}, {10, 10}, {10, 0}, {20, 0}, {20, 10}, {30, 10},
                                                              {30, 20}, {20, 20}, {20, 30}, {10, 30}, {10, 20}, {0, 20}}),
          "a stroke follows the filled border, not the two bars inside it");
    check(cross.row->min_x == -1.25f && cross.row->max_y == 31.25f, "the box of a stroke goes half a width outside");
    const bool outer = holds(line(plate, 0), {{0, 0}, {40, 0}, {40, 40}, {0, 40}});
    const bool inner = holds(line(plate, 1), {{10, 10}, {30, 10}, {30, 30}, {10, 30}});
    check(outer && inner, "a hole has a line of its own");
    check(t.index_of("plain") == NO_RIBBON, "a shape without a stroke bakes no ribbon");
}

void looks(const Baked& b) {
    RecipeTable t;
    if (!t.open(b.recipe_bytes.data(), b.recipe_bytes.size()) || t.count() != 6) return check(false, "six recipes open");
    const RecipeRibbon& cord = t.row(0)->ribbon;
    const RecipeRibbon& ink = t.row(1)->ribbon;
    const RecipeRibbon& cut = t.row(2)->ribbon;
    const RecipeRibbon& flat = t.row(3)->ribbon;
    const RecipeRibbon& bark = t.row(5)->ribbon;
    check(cord.width == 8 && cord.join == static_cast<uint32_t>(RecipeJoin::Round) &&
              cord.cap == static_cast<uint32_t>(RecipeCap::Round) &&
              cord.along == static_cast<uint32_t>(RecipeAlong::Whole) && cord.stop_count == 3,
          "a recipe keeps its line");
    check(cord.stops[0].width == 0.25f && cord.stops[0].rgba == 0xffffffff && cord.stops[1].at == 0.5f &&
              cord.stops[1].width == 1.5f && cord.stops[1].rgba == 0xffcc0080 && cord.stops[2].width == 0,
          "stops keep place, share and colour, white unless told");
    check(ink.width == 2.5f && ink.join == 0 && ink.miter == 4 && ink.cap == 0 && ink.along == 0 && ink.stop_count == 0,
          "only a width gives a miter of four and butt caps");
    check(cut.miter == 2 && cut.width == 1 && cut.cap == static_cast<uint32_t>(RecipeCap::Square) && cut.stop_count == 1,
          "a width below the other records keeps them");
    check(cord.dash.length == 6 && cord.dash.gap == 4 && cord.dash.shift == 0 && cut.dash.length == 0 &&
              cut.dash.gap == 2.5f && cut.dash.shift == -4 && ink.dash.gap == 0,
          "dashes, dots with a cap below them, and a whole line");
    check(flat.texture.along_path == 1 && flat.texture.repeat == 0 && bark.texture.along_path == 1 &&
              bark.texture.repeat == 12.5f && bark.dash.gap == 3 && cord.texture.along_path == 0,
          "a texture along the path, by its proportions and told, with dashes too");
    check(flat.join == static_cast<uint32_t>(RecipeJoin::Bevel) && flat.width == 32767, "a bevel and the widest line");
    check(cord.once == 1 && ink.once == 0 && bark.once == 0, "a line that covers itself once");
    check(t.row(4)->ribbon.width == 0 && t.row(4)->ribbon.miter == 0, "a recipe after a line stays a fill");
}

void baked() {
    Baked b, again;
    if (!bake(b) || !bake(again)) return;
    check(b.ribbon_bytes == again.ribbon_bytes, "a second bake is equal");
    RibbonTable t;
    if (!t.open(b.ribbon_bytes.data(), b.ribbon_bytes.size()) || t.count() != 3) return check(false, "three ribbons open");
    rope(t.find("rope"));
    strokes(t);
    looks(b);
    check(t.ribbon(0).row->recipe == 0 && t.ribbon(1).row->recipe == 1 && t.ribbon(2).row->recipe == 2, "recipes by number");
    check(t.ribbon(3).row == nullptr && std::string(t.name(3)).empty() && t.find(nullptr).row == nullptr,
          "an unknown ribbon is no ribbon");
    uint64_t hash = framework::physics::FNV_OFFSET;
    framework::physics::mix_bytes(hash, b.ribbon_bytes.data(), b.ribbon_bytes.size());
    framework::physics::mix_bytes(hash, b.recipe_bytes.data(), b.recipe_bytes.size());
    std::printf("  ribbons section: %zu bytes, hash with recipes = 0x%016llx\n", b.ribbon_bytes.size(),
                static_cast<unsigned long long>(hash));
    check(hash == GOLDEN, "golden hash of the ribbons and recipes sections");
}

} // namespace

int main() {
    baked();
    std::printf("graphics-ribbon-import: %s - %d cases\n", failures == 0 ? "PASS" : "FAIL", cases);
    return failures == 0 ? 0 : 1;
}
