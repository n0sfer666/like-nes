#include <cstdint>
#include <cstdio>
#include <cstring>

#include "draw_list.hpp"

namespace {

using namespace render;

int fails = 0;

void check(bool ok, const char* what) {
    if (ok) return;
    std::printf("  FAIL: %s\n", what);
    ++fails;
}

QuadRun shape(uint32_t first, uint32_t texture = ANY_TEXTURE) { return {first, 1, texture}; }

bool ranged(const DrawRun& run, uint32_t first, uint32_t count) {
    return run.range.first == first && run.range.count == count;
}

struct Frame {
    DrawItem items[16];
    uint64_t keys[16];
    DrawRun runs[16];
    DrawList list{items, keys};
};

void test_order() {
    Frame f;
    f.list.push(DrawKind::Fields, 3, shape(0));
    f.list.push(DrawKind::Fields, -2, shape(1));
    f.list.push(DrawKind::Fields, 3, shape(2));
    f.list.push(DrawKind::Fields, 0, shape(3));
    f.list.push(DrawKind::Fields, -2, shape(4));
    f.list.push(DrawKind::Fields, -32768, shape(5));
    f.list.push(DrawKind::Fields, 32767, shape(6));
    check(!f.list.built(), "an open list is not ready");
    const uint32_t runs = f.list.build(f.runs);
    const uint32_t expected[] = {5, 1, 4, 3, 0, 2, 6};
    bool same = f.list.count() == 7;
    for (uint32_t i = 0; i < 7; ++i) same = same && f.list.drawn(i).range.first == expected[i];
    check(same, "layers go first, submission order inside a layer");
    check(runs == 1 && ranged(f.runs[0], 0, 7) && f.list.built(), "shapes of any layers join after reordering");
}

void test_breaks() {
    Frame f;
    f.list.push(DrawKind::Fields, 0, shape(0));
    f.list.push(DrawKind::Fields, 0, shape(1, 2));
    f.list.push(DrawKind::Fields, 0, shape(2));
    f.list.push(DrawKind::Fields, 0, shape(3, 5));
    f.list.push(DrawKind::Quads, 0, {0, 4, 5});
    f.list.push(DrawKind::Quads, 0, {4, 2, 5});
    f.list.push(DrawKind::Quads, 0, {9, 1, 5});
    f.list.push(DrawKind::Quads, 0, {10, 1, 5, 1, 0});
    f.list.push(DrawKind::Quads, 0, {11, 2, 5, 1, 1});
    f.list.push(DrawKind::Quads, 0, {13, 1, 5, 1, 7});
    f.list.push(DrawKind::Fields, 0, shape(4));
    const uint32_t runs = f.list.build(f.runs);
    check(runs == 7, "seven runs");
    check(ranged(f.runs[0], 0, 3) && f.runs[0].range.texture == 2, "a plain paint takes the neighbour's texture");
    check(ranged(f.runs[1], 3, 1) && f.runs[1].cause == DrawBreak::Texture, "another texture");
    check(ranged(f.runs[2], 0, 6) && f.runs[2].cause == DrawBreak::Kind, "adjacent sprite batches join");
    check(ranged(f.runs[3], 9, 1) && f.runs[3].cause == DrawBreak::Range, "a gap between batches");
    check(ranged(f.runs[4], 10, 3) && f.runs[4].cause == DrawBreak::Material, "another material");
    check(ranged(f.runs[5], 13, 1) && f.runs[5].cause == DrawBreak::Range, "a gap between parameters");
    check(ranged(f.runs[6], 4, 1) && f.runs[6].cause == DrawBreak::Kind, "shapes keep one numbering");
    check(f.list.breaks(DrawBreak::Kind) == 2 && f.list.breaks(DrawBreak::Texture) == 1 &&
              f.list.breaks(DrawBreak::Material) == 1 && f.list.breaks(DrawBreak::Range) == 2 &&
              f.list.breaks(DrawBreak::First) == 0,
          "every break is counted by its cause");
    check(f.list.build(f.runs) == 7 && f.list.breaks(DrawBreak::Kind) == 2, "a second build gives the same counts");
}

void test_kinds() {
    Frame f;
    f.list.push(DrawKind::Meshes, 1, shape(0));
    f.list.push(DrawKind::Fields, 0, shape(0));
    f.list.push(DrawKind::Meshes, 0, shape(1));
    f.list.push(DrawKind::Meshes, 1, shape(2, 4));
    f.list.push(DrawKind::Fields, 2, shape(1));
    const uint32_t runs = f.list.build(f.runs);
    check(runs == 3 && f.list.breaks(DrawBreak::Kind) == 2, "meshes and fields never share a run");
    check(f.runs[1].kind == DrawKind::Meshes && ranged(f.runs[1], 0, 3) && f.runs[1].range.texture == 4,
          "meshes of two layers join");
    check(ranged(f.runs[0], 0, 1) && ranged(f.runs[2], 1, 1), "each kind keeps its own numbering");
}

void test_passes() {
    Frame f;
    f.list.push(DrawKind::Meshes, 0, shape(0));
    f.list.push(DrawKind::Passes, 1, {.first = 4, .count = 1});
    f.list.push(DrawKind::Meshes, 1, shape(1));
    f.list.push(DrawKind::Passes, 2, {.first = 1, .count = 1});
    f.list.push(DrawKind::Passes, 2, {.first = 2, .count = 1});
    f.list.push(DrawKind::Passes, 2, {.first = 0, .count = 1});
    const uint32_t runs = f.list.build(f.runs);
    check(runs == 5 && f.runs[1].kind == DrawKind::Passes, "a pass cuts the shapes around it");
    check(ranged(f.runs[0], 0, 1) && ranged(f.runs[2], 1, 1), "shapes keep their numbering across a pass");
    check(ranged(f.runs[1], 4, 1) && ranged(f.runs[3], 1, 2) && ranged(f.runs[4], 0, 1),
          "a pass keeps the number the game gave it");
}

void test_limits() {
    DrawItem items[3];
    uint64_t keys[3];
    DrawRun runs[1], enough[3];
    DrawList list(items, keys);
    check(list.push(DrawKind::Quads, 0, {0, 0, 0}) && list.count() == 0, "an empty range takes no place");
    list.push(DrawKind::Quads, 0, {0, 1, 0});
    list.push(DrawKind::Quads, 0, {1, 1, 1});
    list.push(DrawKind::Quads, 0, {2, 1, 2});
    check(!list.push(DrawKind::Quads, 0, {3, 1, 3}) && list.dropped() == 1, "a full list counts what it lost");
    check(list.build(runs) == 1 && list.dropped() == 3, "runs without room are counted too");
    check(list.build(runs) == 1 && list.dropped() == 3, "and are not counted twice");
    check(list.build({}) == 0 && list.dropped() == 4, "no room for runs at all");
    check(list.build(enough) == 3 && list.dropped() == 1, "a later build with room forgets the loss");
    list.clear();
    check(list.count() == 0 && list.dropped() == 0 && !list.built() && list.build(runs) == 0, "clear starts over");
    DrawList narrow(items, std::span(keys).first(1));
    check(narrow.push(DrawKind::Quads, 0, {0, 1, 0}) && !narrow.push(DrawKind::Quads, 0, {1, 1, 0}),
          "the shorter storage decides");
}

void test_names() {
    const DrawBreak all[] = {DrawBreak::First, DrawBreak::Kind, DrawBreak::Texture, DrawBreak::Material,
                             DrawBreak::Range};
    static_assert(sizeof(all) / sizeof(all[0]) == DRAW_BREAKS);
    bool distinct = true;
    for (const DrawBreak a : all)
        for (const DrawBreak b : all)
            distinct = distinct && (a == b) == (std::strcmp(draw_break_name(a), draw_break_name(b)) == 0);
    check(distinct, "every cause has its own name");
}

} // namespace

int main() {
    std::printf("draw list: order, runs and the causes of breaks\n");
    test_order();
    test_breaks();
    test_kinds();
    test_passes();
    test_limits();
    test_names();
    std::printf("render-draw-list: %s\n", fails == 0 ? "PASS" : "FAIL");
    return fails == 0 ? 0 : 1;
}
