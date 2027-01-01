#include <algorithm>

#include "ribbon_test_frame.hpp"

namespace {

using namespace render;
using namespace render::ribbon_test;

void test_path() {
    Frame f;
    const Point path[] = {{0, 0}, {0, 0}, {30, 0}, {30, 0.001f}, {30, 40}};
    check(f.push(path) && f.list.coincident() == 2, "coincident points are thrown out and counted");
    const auto points = f.list.points();
    check(points.size() == 3 && near(points[1].along, 30) && near(points[2].along, 70), "the length goes along");
    check(near(f.list.shapes()[0].length, 70), "an open ribbon ends at its last point");
    const Point ring[] = {{0, 0}, {30, 0}, {30, 40}, {0, 0}};
    RibbonStyle closed = wide();
    closed.closed = true;
    check(f.push(ring, closed), "a ring is taken");
    const RibbonShape& r = f.list.shapes()[1];
    check(r.first == 3 && r.count == 3 && near(r.length, 120) && f.list.coincident() == 3,
          "a ring drops its repeated point and counts the way back");
    check((r.flags & RIBBON_CLOSED) != 0 && r.from < 0 && r.to > r.length, "a whole ring has no ends");
    check(f.push(CORNER, closed) && near(f.list.shapes()[2].length, 120), "a ring closes by itself");
    closed.to = 0.5f;
    check(f.push(ring, closed) && near(f.list.shapes()[3].from, 0) && near(f.list.shapes()[3].to, 60),
          "a part of a ring has two");
}

void test_scale() {
    const Point close[] = {{0, 0}, {30, 0}, {30, 0.01f}};
    Frame f;
    check(f.push(close, wide(), {{}, {1, 0}, 0.1f}) && f.list.coincident() == 1, "a small ribbon joins close points");
    check(f.push(close, wide(), {{}, {1, 0}, 10}) && f.list.coincident() == 1, "a large one keeps them");
    check(f.push(CORNER, wide(), {{}, {0.6f, 0.801f}}), "a nearly unit direction is taken");
    const RibbonShape& r = f.list.shapes()[2];
    check(std::fabs(std::hypot(r.place[2], r.place[3]) - 1) < 1e-6f, "and made unit");
}

void test_fields() {
    Frame f;
    const RibbonStop stops[] = {{0.25f, 1, 0xff0000ff}, {0.75f, 3, 0xff00ff00}};
    RibbonStyle s = wide(10);
    s.join = RibbonJoin::Round, s.cap = RibbonCap::Square, s.miter = 2, s.from = 0.5f, s.profile = stops;
    s.soft = false;
    check(f.push(CORNER, s, {{7, 9}, {0, 1}, 2}), "a ribbon is taken");
    s.along = RibbonProfile::Whole;
    check(f.push(CORNER, s, {{7, 9}, {0, 1}, 2}), "and another one");
    const RibbonShape& r = f.list.shapes()[0];
    check(r.place[0] == 7 && r.place[1] == 9 && r.place[3] == 1 && r.scale == 2 && r.half == 10 && r.miter == 2,
          "the place and the size");
    check(r.reach == 30 && r.stop_width[1] == 3 && r.stop_width[3] == 3 && r.stop_rgba[3] == 0xff00ff00,
          "the last stop fills the rest");
    check(near(r.from, 35) && near(r.to, 70), "the visible part");
    check(near(r.profile_from, 70) && near(r.profile_rate, 1.0f / 70), "the profile runs over the visible part");
    const RibbonShape& w = f.list.shapes()[1];
    check(w.profile_from == 0 && near(w.profile_rate, 1.0f / 140), "or over the whole path");
    check(near(r.stop_at[0], 0.25f) && near(r.stop_at[1], 0.75f) && near(r.stop_at[3], 0.75f), "the stops");
    check(r.flags == (1u | RIBBON_GRAIN | 2u << RIBBON_JOIN_SHIFT | 1u << RIBBON_CAP_SHIFT), "the flags");
    DrawRun runs[2];
    check(f.draws.build(runs) == 1 && runs[0].kind == DrawKind::Ribbons && runs[0].range.count == 2,
          "ribbons share a run");
}

void test_paint() {
    Frame f;
    RibbonStyle s = wide();
    s.fill = paint_gradient({1, 2}, 0xff0000ff, {5, 2}, 0xff00ff00);
    s.to = 0.01f;
    check(f.push(CORNER, s, {{}, {1, 0}, 0.5f}), "a gradient is taken");
    s.fill = paint_texture(3, 0, 0, 8, 4, 2, 3, 16, 8);
    check(f.push(CORNER, s), "a texture is taken");
    const RibbonShape& g = f.list.shapes()[0];
    const RibbonShape& t = f.list.shapes()[1];
    const ShapePaint axis = paint_gradient({1, 2}, 0xff0000ff, {5, 2}, 0xff00ff00);
    check(g.rgba == 0xff0000ff && g.rgba_end == 0xff00ff00 && std::ranges::equal(g.axis, axis.axis), "both ends");
    check(std::ranges::equal(t.texels, s.fill.texels) && t.texels[2] == 16, "the texture rectangle");
    check(g.flags == (static_cast<uint32_t>(PaintKind::Gradient) | SHAPE_SOFT), "a soft edge");
    check(near(g.fade, 0.35f) && near(t.fade, 0.7f), "a piece under a pixel fades");
    RibbonStyle ring = wide(), round = wide();
    ring.closed = true;
    round.cap = RibbonCap::Round, round.to = 0.01f;
    const ShapePlace tiny{{}, {1, 0}, 0.005f};
    check(f.push(CORNER, ring, tiny) && f.push(CORNER, round), "a tiny ring and a round piece are taken");
    check(f.list.shapes()[2].fade == 1 && f.list.shapes()[3].fade == 1, "what has no flat ends does not fade");
    DrawRun runs[2];
    check(f.draws.build(runs) == 1 && runs[0].range.texture == 3, "the texture reaches the run");
}

} // namespace

int main() {
    std::printf("ribbon shape: path, scale, fields and paint\n");
    test_path();
    test_scale();
    test_fields();
    test_paint();
    return verdict("render-ribbon-shape");
}
