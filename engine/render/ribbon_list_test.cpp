#include <vector>

#include "ribbon_test_frame.hpp"

namespace {

using namespace render;
using namespace render::ribbon_test;

constexpr RibbonStop HUGE_STOPS[] = {{0, 9}};

template <typename Change>
void refuse(Frame& f, Change change, const char* what) {
    RibbonStyle s = wide();
    change(s);
    const uint32_t before = f.list.rejected();
    check(!f.push(CORNER, s) && f.list.rejected() == before + 1, what);
}

void test_refusals() {
    Frame f;
    const ShapePlace places[] = {{{NONE, 0}}, {{}, {1, 1}}, {{}, {1, 0}, 0}};
    for (const ShapePlace& p : places) check(!f.push(CORNER, wide(), p), "a broken place is refused");
    for (const Point p : {Point{ENDLESS, 0}, Point{0, ENDLESS}, Point{NONE, 0}, Point{0, NONE}})
        check(!f.push(std::vector<Point>{{0, 0}, p}), "a broken point is refused");
    const Point far[] = {{-3e38f, 0}, {3e38f, 0}};
    check(!f.push(far), "a path longer than a float is refused");
    check(!f.list.push(f.draws, 0, CORNER, {}, wide(), {1, {{0, NONE}}}), "a broken parameter of an effect is refused");
    refuse(f, [](RibbonStyle& s) { s.fill = paint_none(); }, "no paint is refused");
    refuse(f, [](RibbonStyle& s) { s.fill = paint_gradient({NONE, 0}, 1, {9, 0}, 2); }, "a broken paint is refused");
    refuse(f, [](RibbonStyle& s) { s.width = 3e38f, s.profile = HUGE_STOPS; }, "a width past a float is refused");
    for (const float width : {-1.0f, NONE, ENDLESS})
        refuse(f, [&](RibbonStyle& s) { s.width = width; }, "a broken width is refused");
    for (const float miter : {0.5f, NONE, ENDLESS})
        refuse(f, [&](RibbonStyle& s) { s.miter = miter; }, "a broken miter limit is refused");
    const float ranges[][2] = {{-0.1f, 1}, {0, 1.1f}, {0.6f, 0.4f}, {NONE, 1}, {0, NONE}};
    for (const auto& r : ranges)
        refuse(f, [&](RibbonStyle& s) { s.from = r[0], s.to = r[1]; }, "a broken range is refused");
    const RibbonStop many[5] = {}, back[] = {{0.5f}, {0.4f}}, out[] = {{1.5f}}, thin[] = {{0, -1}}, lost[] = {{NONE}},
                     blur[] = {{0, 1}, {1, NONE}};
    for (const std::span<const RibbonStop> stops :
         {std::span<const RibbonStop>(many), std::span<const RibbonStop>(back), std::span<const RibbonStop>(out),
          std::span<const RibbonStop>(thin), std::span<const RibbonStop>(lost), std::span<const RibbonStop>(blur)})
        refuse(f, [&](RibbonStyle& s) { s.profile = stops; }, "a broken profile is refused");
    check(f.untouched() && f.list.rejected() == 29 && f.list.dropped() == 0, "a refusal leaves no trace");
}

void test_effect() {
    Frame f;
    const ShapeMaterial dye{3, {{1, 2, 3, 4, 5, 6, 7, 8}}};
    check(f.push(CORNER) && f.list.push(f.draws, 0, CORNER, {}, wide(), dye), "a ribbon takes a game effect");
    const RibbonShape &plain = f.list.shapes()[0], &dyed = f.list.shapes()[1];
    bool kept = true;
    for (uint32_t i = 0; i < 8; ++i) kept = kept && dyed.params[i] == dye.params.value[i] && plain.params[i] == 0;
    check(kept, "the parameters lie in the ribbon itself");
    check(near(dyed.box[0], 0) && near(dyed.box[1], -4) && near(dyed.box[2], 34) && near(dyed.box[3], 44),
          "and the box of the whole ribbon with them");
    DrawRun runs[2];
    check(f.draws.build(runs) == 2 && runs[0].range.material == NO_MATERIAL && runs[1].range.material == 3, "an effect is a run of its own");
}

void test_nothing() {
    Frame f;
    const Point dot[] = {{5, 5}, {5, 5}, {5, 5}};
    check(f.push({}) && f.push(dot) && f.list.coincident() == 2, "a path without length is not an error");
    RibbonStyle s = wide(0);
    check(f.push(CORNER, s), "zero width draws nothing");
    s = wide();
    s.from = s.to = 0.5f;
    check(f.push(CORNER, s), "an empty range draws nothing");
    s.along = RibbonProfile::Whole;
    check(f.push(CORNER, s), "whatever the profile is bound to");
    check(f.untouched() && f.list.rejected() == 0 && f.list.dropped() == 0, "and nothing is stored");
}

void test_paths() {
    Frame f;
    const std::vector<Point> many(CORNER, CORNER + 3);
    check(f.list.push(f.draws, 0, {many.data(), many.size()}, {}, wide()) && f.list.push(f.draws, 0, many, {}, wide()) &&
              f.list.points().size() == 6 && f.list.points()[2].y == 40 && f.list.points()[5].y == 40,
          "a path is a range or a pointer with a count");
    check(f.list.push(f.draws, 0, {}, {}, wide()) && f.list.shapes().size() == 2, "and may be empty");
}

void test_vanishing() {
    const struct {
        float length, scale, to;
        bool stored;
    } cases[] = {{80, 1, 1e-42f, false}, {80, 1, 1e-40f, false}, {80, 1, 1e-39f, true},
                 {1e30f, 1e-30f, 1e-42f, false}, {1e-3f, 1e3f, 1e-36f, false}, {1e-3f, 1e3f, 1e-34f, true}};
    for (const auto& c : cases) {
        Frame f;
        const Point line[] = {{0, 0}, {c.length, 0}};
        RibbonStyle s = wide();
        s.to = c.to;
        check(f.push(line, s, {{}, {1, 0}, c.scale}), "a vanishing range is not an error");
        check(f.untouched() != c.stored, "a range below a normal float draws nothing");
        check(!c.stored || std::isfinite(f.list.shapes()[0].profile_rate), "and the rest keep a finite profile");
        check(f.list.rejected() == 0 && f.list.dropped() == 0, "nor is it counted as lost");
    }
}

void test_order() {
    Frame f;
    for (const int16_t layer : {int16_t{2}, int16_t{1}}) f.list.push(f.draws, layer, CORNER, {}, wide());
    DrawRun runs[2];
    check(f.draws.build(runs) == 1 && runs[0].range.first == 0 && runs[0].range.count == 2,
          "layers renumber the ribbons into one run");
    check(f.draws.drawn(0).layer == 1, "the lower layer goes first");
}

void test_room() {
    Frame points(5);
    check(points.push(CORNER) && !points.push(CORNER) && points.list.dropped() == 1, "full points count what is lost");
    check(points.list.points().size() == 3 && points.draws.count() == 1, "and keep no part of it");
    Frame ribbons(16, 1);
    check(ribbons.push(CORNER) && !ribbons.push(CORNER) && ribbons.list.dropped() == 1, "so does a full list");
    Frame draws(16, 4, 1);
    check(draws.push(CORNER) && !draws.push(CORNER), "a full draw list refuses the ribbon");
    check(draws.list.shapes().size() == 1 && draws.list.points().size() == 3 && draws.draws.dropped() == 1,
          "and no orphan is left");
    draws.list.clear();
    draws.draws.clear();
    check(draws.untouched() && draws.push(CORNER), "clear starts over");
    Frame tight(3);
    RibbonStyle ring = wide();
    ring.closed = true;
    const Point again[] = {{0, 0}, {30, 0}, {30, 40}, {30, 0}}, home[] = {{0, 0}, {30, 0}, {30, 40}, {0, 0}, {0, 0}};
    const Point away[] = {{0, 0}, {30, 0}, {30, 40}, {0, 0}, {30, 40}};
    check(!tight.push(again, ring) && !tight.push(away, ring) && tight.list.dropped() == 2, "a ring needs its room");
    check(tight.push(again, wide(0)) && tight.list.dropped() == 2, "an invisible ribbon needs none");
    Frame full(2);
    const Point line[] = {{0, 0}, {9, 0}}, dot[] = {{3, 3}, {3, 3}};
    check(full.push(line) && full.push(std::span(dot).first(1)) && full.push(dot) && full.list.dropped() == 0,
          "a path without length needs none either");
    check(tight.push(home, ring) && tight.list.points().size() == 3 && tight.list.coincident() == 2,
          "nor does the way home");
}

} // namespace

int main() {
    std::printf("ribbon list: refusals, order and room\n");
    test_refusals();
    test_effect();
    test_nothing();
    test_paths();
    test_vanishing();
    test_order();
    test_room();
    return verdict("render-ribbon-list");
}
