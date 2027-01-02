#include <cstdio>
#include <string>

#include "baked_ribbons.hpp"
#include "recipe_book.hpp"
#include "ribbon_lines.hpp"

namespace {

using namespace framework::graphics;
using baked_ribbons::Book;

int fails = 0;

void check(bool ok, const std::string& what) {
    if (ok) return;
    std::printf("  FAIL: %s\n", what.c_str());
    ++fails;
}

const char* const PAIR = "ribbon|pair|band\npath|M0 0H10 M0 20H10V30H0Z\n";

bool bake(const std::string& text, Book& out) {
    std::string error;
    const bool ok = baked_ribbons::bake("scale|1|1\n" + text, out, error);
    check(ok, "the book bakes: " + error);
    return ok;
}

struct Frame {
    render::DrawItem items[8];
    uint64_t keys[8];
    render::RibbonPoint points[16];
    render::RibbonShape shapes[8];
    render::DrawRun runs[8];
    render::DrawList draws{items, keys};
    render::RibbonList list{points, shapes};
};

void test_lines() {
    Book b;
    RecipeBook book;
    std::string error;
    if (!bake(std::string("recipe|band|solid|ff8040\nwidth|3\n") + PAIR, b)) return;
    check(book.load(b.recipes, {{}, {}, nullptr, &b.ribbons}, error), "the recipes load: " + error);
    const RibbonView pair = b.ribbons.find("pair");
    const RibbonLook look = book.ribbon_look(pair.row->recipe, ribbon_box(*pair.row));
    Frame f;
    check(push_ribbon(f.list, f.draws, 3, pair, {{5, 6}}, look), "a ribbon of two lines is taken");
    const auto shapes = f.list.shapes();
    const auto points = f.list.points();
    if (shapes.size() != 2 || points.size() != 6) return check(false, "every line is a shape of its own");
    check((shapes[0].flags & render::RIBBON_CLOSED) == 0 && (shapes[1].flags & render::RIBBON_CLOSED) != 0,
          "a line is closed by its own mark");
    check(points[1].x == 10 && points[1].y == 0 && points[1].along == 10, "the first line keeps its points");
    bool second = shapes[1].first == 2 && shapes[1].count == 4 && shapes[1].length == 40;
    for (std::size_t i = 0; i < 4; ++i)
        second = second && points[2 + i].x == pair.points[2 + i].x && points[2 + i].y == pair.points[2 + i].y;
    check(second, "the second line starts after the first");
    check(f.draws.build(f.runs) == 1 && f.runs[0].layer == 3 && f.runs[0].range.count == 2, "both lie in the asked layer");

    check(!push_ribbon(f.list, f.draws, 0, b.ribbons.find("absent"), {}, look) && f.list.rejected() == 1,
          "a ribbon that is not in the table is refused");
    RibbonLook dyed = look;
    dyed.material.material = 1;
    dyed.material.params.value[0] = 7;
    Frame effect;
    check(push_ribbon(effect.list, effect.draws, 0, pair, {}, dyed) && effect.draws.build(effect.runs) == 1 &&
              effect.runs[0].range.material == 1, "the effect of the recipe reaches the list");
    for (const render::RibbonShape& shape : effect.list.shapes())
        check(shape.params[0] == 7 && shape.box[2] > 0 && shape.box[3] > 0, "every line has its parameters and its box");
    Frame tight;
    tight.list = render::RibbonList(std::span(tight.points).first(4), tight.shapes);
    check(!push_ribbon(tight.list, tight.draws, 0, pair, {}, look) && tight.list.shapes().size() == 1 &&
              tight.list.dropped() == 1, "a line without room is counted and the others are drawn");
    RibbonView turned = pair;
    const RibbonLine swapped[] = {pair.lines[1], pair.lines[0]};
    turned.lines = swapped;
    Frame last;
    last.list = render::RibbonList(std::span(last.points).first(3), last.shapes);
    check(!push_ribbon(last.list, last.draws, 0, turned, {}, look) && last.list.shapes().size() == 1,
          "a refused line does not stop the next one");
    Frame torn;
    RibbonView less = pair, more = pair;
    less.points = pair.points.first(5);
    more.lines = pair.lines.first(1);
    check(!push_ribbon(torn.list, torn.draws, 0, less, {}, look) && !push_ribbon(torn.list, torn.draws, 0, more, {}, look) &&
              torn.list.rejected() == 2 && torn.list.shapes().empty() && torn.draws.count() == 0,
          "a ribbon whose lines do not add up to its points is refused");
}

void test_looks() {
    Book b;
    RecipeBook book;
    std::string error;
    if (!bake("recipe|a|solid|11223344\nwidth|8\njoin|miter|3\ncap|square\nprofile|whole|0,0.5|0.25,2,ff000080\n"
              "recipe|b|solid|ffffff\nedge|hard\nwidth|2.5\njoin|bevel\ncap|round\nprofile|visible|0,1\n"
              "recipe|c|gradient|0,0|000000|1,1|ffffff\nwidth|1.5\njoin|round\npattern|dash|6|4|-1\noverlap|once\n", b))
        return;
    check(book.load(b.recipes, {}, error) && book.count() == 3, "three recipes load: " + error);
    const RibbonLook a = book.ribbon_look(0, {}), h = book.ribbon_look(1, {}), c = book.ribbon_look(2, {-2, -4, 6, 8});
    check(a.style.width == 8 && a.style.join == render::RibbonJoin::Miter && a.style.miter == 3 &&
              a.style.cap == render::RibbonCap::Square && a.style.along == render::RibbonProfile::Whole && a.style.soft &&
              a.style.fill.rgba == 0x11223344, "a line of the first recipe");
    check(a.style.profile.size() == 2 && a.style.profile[0].width == 0.5f && a.style.profile[0].rgba == 0xffffffff &&
              a.style.profile[1].at == 0.25f && a.style.profile[1].width == 2 && a.style.profile[1].rgba == 0xff000080,
          "its profile");
    check(h.style.join == render::RibbonJoin::Bevel && h.style.cap == render::RibbonCap::Round && !h.style.soft &&
              h.style.along == render::RibbonProfile::Visible && h.style.width == 2.5f && h.style.profile.size() == 1,
          "a line of the second recipe");
    check(c.style.join == render::RibbonJoin::Round && c.style.cap == render::RibbonCap::Butt && c.style.profile.empty() &&
              c.style.fill.axis[0] == -2 && c.style.fill.axis[3] == 8, "a gradient lies over the given box");
    check(c.style.dash.length == 6 && c.style.dash.gap == 4 && c.style.dash.shift == -1 && a.style.dash.gap == 0,
          "the dashes of the third recipe");
    check(c.style.once && !a.style.once && !h.style.once, "only the third recipe covers itself once");
    check(!a.style.closed && a.style.from == 0 && a.style.to == 1, "a recipe leaves the line and its range to the caller");
    const RibbonLook none = book.ribbon_look(NO_RECIPE, {});
    check(none.style.width == 1 && none.style.fill.rgba == 0xffffffff && none.style.profile.empty(),
          "no recipe is a white line one unit wide");
    Book other;
    if (!bake(std::string("recipe|x|solid|ffffff\nwidth|1\nrecipe|y|solid|ffffff\nwidth|1\nrecipe|z|solid|ffffff\nwidth|1\n"
                          "recipe|band|solid|ffffff\nwidth|3\n") + PAIR, other))
        return;
    check(!book.load(b.recipes, {{}, {}, nullptr, &other.ribbons}, error) && book.ribbon_look(0, {}).style.width == 1,
          "a refused book keeps no line of the book before it");
}

void test_textures() {
    Book b;
    RecipeBook book;
    std::string error;
    if (!bake("recipe|a|texture|weave|2,3,8,4|0.25,0,0.5,1|ffffff\nwidth|8\npattern|texture\n"
              "recipe|b|texture|weave|0,0,8,4|0,0,1,1|ffffff\nwidth|8\npattern|texture|5\npattern|dash|6|4\n"
              "recipe|c|texture|weave|0,0,8,4|0,0,1,1|ffffff\nwidth|8\n", b))
        return;
    const NamedTexture weave{"weave", 7};
    check(book.load(b.recipes, {{&weave, 1}, {}, nullptr, nullptr}, error), "the recipes load: " + error);
    const RibbonLook a = book.ribbon_look(0, {}), told = book.ribbon_look(1, {}), flat = book.ribbon_look(2, {0, 0, 20, 10});
    check(a.style.texture.along_path && a.style.texture.repeat == 0 && a.style.fill.texture == 7, "a texture along the path");
    check(told.style.texture.along_path && told.style.texture.repeat == 5 && told.style.dash.gap == 4, "a told repeat");
    check(!flat.style.texture.along_path && flat.style.fill.axis[2] == 20 && flat.style.fill.axis[3] == 10,
          "a texture over the box unless told");
    Frame f;
    const render::Point path[] = {{0, 0}, {40, 0}};
    check(f.list.push(f.draws, 0, path, {}, a.style) && f.list.push(f.draws, 0, path, {}, told.style),
          "a texture along the path needs no box");
}

void refused(const Book& recipes, const RecipeSources& sources, const std::string& want) {
    RecipeBook book;
    std::string error;
    check(!book.load(recipes.recipes, sources, error) && error == want && book.count() == 0,
          "wanted \"" + want + "\", got \"" + error + "\"");
}

void test_refusals() {
    Book line, second, fill;
    if (!bake(std::string("recipe|band|solid|ffffff\nwidth|3\n") + PAIR, line) ||
        !bake(std::string("recipe|other|solid|ffffff\nwidth|3\nrecipe|band|solid|ffffff\nwidth|3\n") + PAIR, second) ||
        !bake("recipe|paint|solid|ffffff\nshape|box|evenodd|paint\npath|M0 0H8V8Z\n", fill))
        return;
    refused(line, {{}, {}, nullptr, &second.ribbons}, "ribbon 'pair' names recipe 1 of 1");
    refused(fill, {{}, {}, nullptr, &line.ribbons},
            "ribbon 'pair' names recipe 'paint', which has no width and fills only shapes");
    refused(line, {{}, {}, &fill.shapes, &line.ribbons},
            "shape 'box' names recipe 'band', which has a width and draws only ribbons and strokes");
}

} // namespace

int main() {
    std::printf("ribbon lines: baked ribbons and their recipes in the list of a frame\n");
    test_lines();
    test_looks();
    test_textures();
    test_refusals();
    std::printf("framework-ribbon-lines: %s\n", fails == 0 ? "PASS" : "FAIL");
    return fails == 0 ? 0 : 1;
}
