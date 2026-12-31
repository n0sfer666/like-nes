#include <cstdint>
#include <cstdio>

#include "fixtrig.hpp"
#include "shape_place.hpp"
#include "sprite_draws.hpp"

namespace {

using namespace framework::graphics;
using framework::Vec2;

int fails = 0;

void check(bool ok, const char* what) {
    if (ok) return;
    std::printf("  FAIL: %s\n", what);
    ++fails;
}

fix32 whole(int32_t v) { return fix32::from_int(v); }

void test_place() {
    const Viewport view{{whole(160), whole(90)}, whole(2), 3};
    const framework::Rot turn = framework::rotation(fix32::from_raw(fix32::ONE / 4));
    const render::ShapePlace p =
        place_shape({whole(12), whole(-5)}, {turn.c, turn.s}, fix32::from_raw(fix32::ONE / 2), view,
                    {whole(10), whole(1)});
    const Vec2 screen = world_to_screen(view, {whole(10), whole(1)}, {whole(12), whole(-5)});
    check(p.at.x == static_cast<float>(screen.x.to_int()) && p.at.y == static_cast<float>(screen.y.to_int()),
          "a shape stands where a sprite of the same point does");
    check(p.at.x == 172 && p.at.y == 54, "and that is the zoomed offset from the camera");
    check(p.dir.x == 0 && p.dir.y == 1, "a quarter turn keeps its sign");
    check(p.scale == 3, "zoom, pixels per unit and the own scale multiply");
}

struct Feed {
    Sprite storage[8];
    uint64_t sort[8];
    SpriteList list{storage, sort, 8};
    render::Quad quads[8];
    render::DrawItem items[8];
    uint64_t keys[8];
    render::DrawRun runs[8];
    render::DrawList draws{items, keys};
    Batch batches[8];

    void add(int16_t layer) {
        Sprite s;
        s.half = {whole(1), whole(1)};
        s.layer = layer;
        list.push(s);
    }
    QuadStats feed(std::span<render::Quad> room, uint32_t base) {
        const uint32_t count = list.build(batches, 8);
        const TextureSize size{4, 4};
        return draw_sprites(draws, list, std::span(batches).first(count), {}, {&size, 1}, room, base);
    }
};

void test_layers() {
    Feed f;
    for (const int layer : {2, 0, 0, 2, 5}) f.add(static_cast<int16_t>(layer));
    const uint32_t batches = f.list.build(f.batches, 8);
    check(batches == 1, "sprites of several layers are one batch");
    f.draws.push(render::DrawKind::Fields, 1, {0, 1, render::ANY_TEXTURE});
    const QuadStats stats = f.feed(f.quads, 10);
    check(stats.quads == 5 && stats.runs == 3 && stats.rejected == 0 && stats.dropped == 0, "it is cut by layers");
    const uint32_t runs = f.draws.build(f.runs);
    check(runs == 3, "a shape splits the sprites only where its layer is");
    check(f.runs[0].range.first == 10 && f.runs[0].range.count == 2 && f.runs[0].layer == 0, "sprites under the shape");
    check(f.runs[1].kind == render::DrawKind::Fields, "the shape");
    check(f.runs[2].range.first == 12 && f.runs[2].range.count == 3 && f.runs[2].layer == 2, "sprites above it");
}

void test_room() {
    Feed f;
    for (const int layer : {0, 0, 1, 1}) f.add(static_cast<int16_t>(layer));
    const QuadStats stats = f.feed(std::span(f.quads).first(3), 0);
    check(stats.quads + stats.dropped == 4 && stats.dropped > 0, "sprites without room are counted");
    f.draws.build(f.runs);
    uint32_t drawn = 0;
    for (uint32_t i = 0; i < f.draws.count(); ++i) drawn += f.draws.drawn(i).range.count;
    check(drawn == stats.quads, "and are not drawn");
}

void test_tight_list() {
    Feed f;
    for (const int layer : {0, 1, 1, 2}) f.add(static_cast<int16_t>(layer));
    f.draws = render::DrawList(std::span(f.items).first(1), f.keys);
    const QuadStats stats = f.feed(f.quads, 0);
    check(stats.quads == 1 && stats.runs == 1 && stats.dropped == 3, "sprites the draw list has no room for are counted");
}

} // namespace

int main() {
    std::printf("shape feed: a world place for a shape and sprites in the common draw list\n");
    test_place();
    test_layers();
    test_room();
    test_tight_list();
    std::printf("framework-shape-feed: %s\n", fails == 0 ? "PASS" : "FAIL");
    return fails == 0 ? 0 : 1;
}
