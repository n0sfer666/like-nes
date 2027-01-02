#include <cstdio>
#include <cstring>
#include <limits>
#include <string>
#include <vector>

#include "recipe_read.hpp"
#include "ribbon_read.hpp"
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

const char* const BOOK = "scale|1|2\nribbon|rope|cord\npath|M0 0H8V8H4 M0 0H8V8Z M0 0H8\nribbon|bar|cord\npath|M1 1H9\n"
                         "recipe|cord|solid|806040\nwidth|2\nprofile|whole|0,1|0.5,0\n"
                         "recipe|cloth|texture|weave|0,0,8,4|0,0,1,1|ffffff\nwidth|2\npattern|texture|6\n";

struct Bytes {
    std::vector<uint8_t> ribbons, recipes;
};

Bytes bake() {
    std::vector<ShapeSrc> shapes;
    std::vector<RecipeSrc> recipes;
    std::vector<RibbonSrc> ribbons;
    Bytes out;
    std::string error;
    check(import_shapes("a.shape", BOOK, shapes, recipes, ribbons, error) &&
              bake_ribbons(ribbons, out.ribbons, error, recipes) && bake_recipes(recipes, out.recipes, error),
          "the book bakes: " + error);
    return out;
}

template <class T, class Table, class Change>
void broken(const std::vector<uint8_t>& good, std::size_t at, const std::string& what, Change change) {
    std::vector<uint8_t> bytes = good;
    if (bytes.size() < at + sizeof(T)) return check(false, what + ": past the section");
    T value;
    std::memcpy(&value, bytes.data() + at, sizeof(T));
    change(value);
    std::memcpy(bytes.data() + at, &value, sizeof(T));
    Table t;
    check(bytes != good && !t.open(bytes.data(), bytes.size()) && !t.valid() && t.count() == 0, what);
}

constexpr std::size_t HEADER = sizeof(framework::core::SectionHeader);
constexpr float NOT_A_NUMBER = std::numeric_limits<float>::quiet_NaN();

void rows(const std::vector<uint8_t>& good) {
    RibbonTable t;
    if (!t.open(good.data(), good.size()) || t.count() != 2) return check(false, "the sound section opens");
    for (std::size_t size = 0; size < good.size(); ++size)
        if (t.open(good.data(), size)) check(false, "a section cut to " + std::to_string(size) + " bytes opens");
    if (!t.open(good.data(), good.size())) return;
    const RibbonRow first = *t.ribbon(0).row;
    const auto row = [&](const std::string& what, std::size_t index, auto change) {
        broken<RibbonRow, RibbonTable>(good, HEADER + index * sizeof(RibbonRow), what, change);
    };
    row("two ribbons with one name open", 1, [&](RibbonRow& r) { r.name_offset = first.name_offset; });
    row("a name read from the middle opens", 1, [](RibbonRow& r) { r.name_offset += 1; });
    row("a ribbon without lines opens", 1, [](RibbonRow& r) { r.line_count = 0; });
    row("lines over another ribbon open", 1, [](RibbonRow& r) { r.line_offset -= uint32_t{sizeof(RibbonLine)}; });
    row("points over another ribbon open", 1, [&](RibbonRow& r) { r.point_offset = first.point_offset; });
    row("points the lines do not take open", 1, [](RibbonRow& r) { r.point_count -= 1; });
    row("points past the section open", 1, [](RibbonRow& r) { r.point_count = MAX_RIBBON_POINTS; });
    row("a ribbon without a recipe opens", 0, [](RibbonRow& r) { r.recipe = NO_RECIPE; });
    row("a box smaller than its points opens", 0, [](RibbonRow& r) { r.max_x = 7; });
    row("an empty box opens", 1, [](RibbonRow& r) { r.min_y = r.max_y = 1; });
    row("a box that is not a number opens", 0, [](RibbonRow& r) { r.min_x = NOT_A_NUMBER; });
    row("a box without an end opens", 0, [](RibbonRow& r) { r.max_x = std::numeric_limits<float>::infinity(); });
    row("a scale of zero opens", 0, [](RibbonRow& r) { r.min_scale = 0; });
    row("crossed scales open", 0, [](RibbonRow& r) { r.min_scale = 3; });
    const auto line = [&](const std::string& what, auto change) {
        broken<RibbonLine, RibbonTable>(good, first.line_offset, what, change);
    };
    line("a line of one point opens", [](RibbonLine& l) { l.point_count = 1; });
    line("points no line takes open", [](RibbonLine& l) { l.point_count -= 1; });
    line("a line longer than the ribbon opens", [](RibbonLine& l) { l.point_count = 0x7fffffff; });
    line("an unknown kind of line opens", [](RibbonLine& l) { l.closed = 2; });
    const auto dot = [&](const std::string& what, std::size_t index, auto change) {
        broken<RibbonDot, RibbonTable>(good, first.point_offset + index * sizeof(RibbonDot), what, change);
    };
    dot("a point that is not a number opens", 2, [](RibbonDot& p) { p.y = NOT_A_NUMBER; });
    dot("a point outside the box opens", 2, [](RibbonDot& p) { p.y = 100; });
    dot("a line of one place opens", first.point_count + 1, [](RibbonDot& p) { p.x = 1; });
}

void recipes(const std::vector<uint8_t>& good) {
    RecipeTable t;
    if (!t.open(good.data(), good.size())) return check(false, "the sound recipes open");
    const auto recipe = [&](const std::string& what, auto change) {
        broken<RecipeRow, RecipeTable>(good, HEADER, what, [&](RecipeRow& r) { change(r.ribbon); });
    };
    recipe("a negative width opens", [](RecipeRibbon& r) { r.width = -1; });
    recipe("a width that is not a number opens", [](RecipeRibbon& r) { r.width = NOT_A_NUMBER; });
    recipe("a width past the limit opens", [](RecipeRibbon& r) { r.width = 40000; });
    recipe("a line without a width opens", [](RecipeRibbon& r) { r.width = 0; });
    recipe("an unknown join opens", [](RecipeRibbon& r) { r.join = 3; });
    recipe("an unknown cap opens", [](RecipeRibbon& r) { r.cap = 3; });
    recipe("an unknown profile opens", [](RecipeRibbon& r) { r.along = 2; });
    recipe("a miter limit under one opens", [](RecipeRibbon& r) { r.miter = 0.5f; });
    recipe("five stops open", [](RecipeRibbon& r) { r.stop_count = 5; });
    recipe("a stop past the count opens", [](RecipeRibbon& r) { r.stop_count = 1; });
    recipe("stops out of order open", [](RecipeRibbon& r) { r.stops[0].at = 0.75f; });
    recipe("a stop past the end opens", [](RecipeRibbon& r) { r.stops[1].at = 1.5f; });
    recipe("a stop of negative width opens", [](RecipeRibbon& r) { r.stops[1].width = -1; });
    recipe("a dash without a gap opens", [](RecipeRibbon& r) { r.dash = {4, 0, 0}; });
    recipe("a shift without a gap opens", [](RecipeRibbon& r) { r.dash = {0, 0, 4}; });
    recipe("a negative dash opens", [](RecipeRibbon& r) { r.dash = {-1, 4, 0}; });
    recipe("a negative gap opens", [](RecipeRibbon& r) { r.dash = {4, -1, 0}; });
    recipe("a dash past the limit opens", [](RecipeRibbon& r) { r.dash = {40000, 4, 0}; });
    recipe("a gap past the limit opens", [](RecipeRibbon& r) { r.dash = {4, 40000, 0}; });
    recipe("a shift past the limit opens", [](RecipeRibbon& r) { r.dash = {4, 4, -40000}; });
    recipe("a dash that is not a number opens", [](RecipeRibbon& r) { r.dash = {NOT_A_NUMBER, 4, 0}; });
    recipe("a gap that is not a number opens", [](RecipeRibbon& r) { r.dash = {4, NOT_A_NUMBER, 0}; });
    recipe("a shift that is not a number opens", [](RecipeRibbon& r) { r.dash = {4, 4, NOT_A_NUMBER}; });
    recipe("a dot without a cap opens", [](RecipeRibbon& r) { r.dash = {0, 4, 0}, r.cap = 0; });
    recipe("a dash without a width opens", [](RecipeRibbon& r) { r = {}, r.dash = {4, 4, 0}; });
    recipe("stops without any width open", [](RecipeRibbon& r) { r.stops[0].width = 0; });
    recipe("a solid colour along the path opens", [](RecipeRibbon& r) { r.texture = {1, 0}; });
    recipe("an unknown overlap opens", [](RecipeRibbon& r) { r.once = 2; });
    recipe("an overlap without a width opens", [](RecipeRibbon& r) { r = {}, r.once = 1; });
    const auto cloth = [&](const std::string& what, auto change) {
        broken<RecipeRow, RecipeTable>(good, HEADER + sizeof(RecipeRow), what, [&](RecipeRow& r) { change(r.ribbon); });
    };
    cloth("an unknown way of a texture opens", [](RecipeRibbon& r) { r.texture.along_path = 2; });
    cloth("a repeat of a texture that does not follow the path opens", [](RecipeRibbon& r) { r.texture.along_path = 0; });
    cloth("a negative repeat opens", [](RecipeRibbon& r) { r.texture.repeat = -1; });
    cloth("a repeat past the limit opens", [](RecipeRibbon& r) { r.texture.repeat = 40000; });
    cloth("a repeat that is not a number opens", [](RecipeRibbon& r) { r.texture.repeat = NOT_A_NUMBER; });
    cloth("a texture along a path without a width opens", [](RecipeRibbon& r) { r = {}, r.texture.along_path = 1; });
}

} // namespace

int main() {
    const Bytes b = bake();
    rows(b.ribbons);
    recipes(b.recipes);
    std::printf("graphics-ribbon-section: %s - %d cases\n", failures == 0 ? "PASS" : "FAIL", cases);
    return failures == 0 ? 0 : 1;
}
