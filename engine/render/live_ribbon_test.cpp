#include "live_ribbon.hpp"

#include <algorithm>
#include <utility>

#include "ribbon_test_frame.hpp"

namespace {

using namespace render;
using namespace render::ribbon_test;

bool holds(const LiveRibbon& live, std::span<const Point> want) {
    return std::ranges::equal(live.points(), want, [](Point a, Point b) { return a.x == b.x && a.y == b.y; });
}

Point walk(uint32_t i) { return {3 * static_cast<float>(i), i % 2 == 0 ? 0.0f : 4.0f}; }

void test_trail() {
    LiveRibbon live(3);
    check(live.capacity() == 3 && live.points().empty() && live.path().empty(), "a live ribbon starts empty");
    const Point* const room = live.points().data();
    const Point told[] = {{0, 0}, {3, 4}, {3, 10}, {5, 10}, {5, 11}, {6, 11}, {6, 15}, {9, 15}, {9, 16}};
    const double start[] = {0, 0, 0, 5, 11, 13, 14, 15, 19};
    for (std::size_t i = 0; i < std::size(told); ++i) {
        const std::size_t kept = std::min<std::size_t>(i + 1, 3);
        check(live.add_point(told[i]), "a point is taken");
        check(holds(live, std::span(told).subspan(i + 1 - kept, kept)), "the newest points are kept in order");
        check(live.path().size() == kept && live.path().start() == start[i], "and the walked way is remembered");
        const Point* const now = live.points().data();
        check(now >= room && now + kept <= room + 6, "the room is never grown");
    }
    live.clear();
    check(live.points().empty() && live.path().start() == 0 && live.add_point({1, 2}) && live.points().size() == 1,
          "a cleared ribbon starts anew");
}

void test_rope() {
    LiveRibbon live(3);
    for (uint32_t i = 0; i < 8; ++i) check(live.add_point(walk(i)), "a point is taken");
    check(live.path().start() > 0 && live.set_points(CORNER) && holds(live, CORNER) && live.path().start() == 0,
          "a rope is laid anew from zero");
    const Point longer[] = {{0, 0}, {1, 0}, {2, 0}, {3, 0}};
    const Point broken[] = {{0, 0}, {1, NONE}}, endless[] = {{ENDLESS, 0}};
    check(!live.set_points(longer) && holds(live, CORNER), "a rope longer than the room is refused whole");
    check(!live.set_points(broken) && !live.set_points(endless) && holds(live, CORNER), "so is a broken one");
    check(live.add_point({30, 50}) && live.path().start() == 30, "a trail goes on from a rope");
    check(live.set_points(live.points().subspan(1)) && live.points().size() == 2 && live.points()[1].y == 50,
          "a ribbon takes a part of itself");
    check(live.set_points(live.points()) && live.points().size() == 2, "or the whole");
    check(live.set_points({}) && live.points().empty(), "a rope of nothing is empty");
}

void test_refusals() {
    LiveRibbon live(2);
    for (uint32_t i = 0; i < 3; ++i) check(live.add_point(walk(i)), "a point is taken");
    const double start = live.path().start();
    for (const Point p : {Point{NONE, 0}, Point{0, NONE}, Point{ENDLESS, 0}, Point{0, -ENDLESS}})
        check(!live.add_point(p) && live.points().size() == 2 && live.path().start() == start, "a broken point is refused");
    LiveRibbon none(0);
    check(!none.add_point({1, 1}) && none.points().empty() && none.set_points({}) && !none.set_points(CORNER),
          "a ribbon without room takes nothing");
    LiveRibbon single(1);
    check(single.add_point({0, 0}) && single.add_point({3, 4}) && single.add_point({3, 5}) &&
              single.points().size() == 1 && single.points()[0].y == 5 && single.path().start() == 6,
          "room for one point still walks");
}

LiveRibbon walked(uint32_t room, uint32_t steps) {
    LiveRibbon live(room);
    for (uint32_t i = 0; i < steps; ++i) check(live.add_point(walk(i)), "a point is taken");
    return live;
}

void test_ownership() {
    LiveRibbon live = walked(3, 5);
    const Point kept[] = {walk(2), walk(3), walk(4)};
    const LiveRibbon copy = live;
    check(live.add_point(walk(5)) && holds(copy, kept) && copy.path().start() == 10, "a copy lives on its own");
    LiveRibbon taken = std::move(live);
    check(taken.points().size() == 3 && taken.path().start() == 15 && taken.add_point(walk(6)), "a moved ribbon goes on");
    check(live.capacity() == 0 && live.path().empty() && live.path().start() == 0 && !live.add_point({1, 1}),
          "and leaves nothing behind");
    check(live.points().data() == LiveRibbon(0).points().data(), "not even a place in the old room");
    live = copy;
    check(holds(live, kept) && live.capacity() == 3 && live.path().start() == 10, "an emptied one takes a copy");
    taken = std::move(live);
    check(holds(taken, kept) && taken.path().start() == 10 && live.path().empty() && live.capacity() == 0,
          "or gives itself away again");
}

float turned(float along, float shift, float period) {
    const float at = std::fmod(along + shift, period);
    return std::min(at, period - at) < 1e-3f ? 0 : at;
}

void test_pattern_stays() {
    LiveRibbon live(6);
    RibbonStyle dashed = wide(), rolled = wide();
    dashed.dash = {6, 5, 2};
    rolled.fill = paint_texture(0, 0, 0, 16, 8, 0, 0, 16, 8);
    rolled.texture = {true, 7};
    uint32_t moved = 0;
    for (uint32_t i = 0; i < 40; ++i) {
        check(live.add_point(walk(i)), "a point is taken");
        if (i == 0) continue;
        Frame f;
        check(f.list.push(f.draws, 0, live.path(), {}, dashed) && f.list.push(f.draws, 0, live.path(), {}, rolled),
              "a live ribbon is drawn by the same list");
        const float last = f.list.points()[f.list.shapes()[0].count - 1].along, way = 5 * static_cast<float>(i);
        const RibbonShape& d = f.list.shapes()[0];
        const RibbonShape& t = f.list.shapes()[1];
        check(near(turned(last, d.dash[2], 11), turned(way, 2, 11)), "a dash stays where it was drawn");
        check(near(turned(last, t.axis[0], 7), turned(way, 0, 7)), "so does a texture");
        check(near(d.start + last, way) && d.start == t.start, "an effect sees the whole way");
        moved += near(turned(last, 2, 11), turned(way, 2, 11)) ? 0u : 1u;
    }
    check(moved > 20, "without the walked way the dashes would crawl");
}

void test_start() {
    Frame f;
    RibbonStyle ring = wide();
    ring.closed = true;
    ring.dash = {6, 5, 0};
    const auto from = [](double start) { return RibbonPath(CORNER, std::size(CORNER), start); };
    check(f.list.push(f.draws, 0, from(5.5), {}, ring) && near(f.list.shapes()[0].dash[2], 60 / 11.0f),
          "a ring fits the walked way to its dashes");
    ring.dash = {};
    ring.fill = paint_texture(0, 0, 0, 16, 8, 0, 0, 16, 8);
    ring.texture = {true, 11};
    check(f.list.push(f.draws, 0, from(16.5), {}, ring) && near(f.list.shapes()[1].axis[0], 60 / 11.0f),
          "and to its texture");
    RibbonStyle far = wide();
    far.dash = {6, 4, 0};
    check(f.list.push(f.draws, 0, from(1e9 + 3.25), {}, far) && near(f.list.shapes()[2].dash[2], 3.25f),
          "a long way keeps its fraction");
    const uint32_t before = f.list.rejected();
    for (const double start : {double{NONE}, double{ENDLESS}, -double{ENDLESS}, 1e39})
        check(!f.list.push(f.draws, 0, from(start), {}, far), "a broken start is refused");
    check(f.list.rejected() == before + 4 && f.list.shapes().size() == 3, "and leaves no trace");
}

} // namespace

int main() {
    test_trail();
    test_rope();
    test_refusals();
    test_ownership();
    test_pattern_stays();
    test_start();
    return verdict("render-live-ribbon");
}
