#include <cstdint>
#include <cstdio>
#include <limits>

#include "cel_quads.hpp"
#include "fixtrig.hpp"
#include "layer_quads.hpp"
#include "quad_place.hpp"

namespace {

using namespace framework::graphics;
using framework::Vec2;

int fails = 0;

void check(bool ok, const char* what) {
    if (ok) return;
    std::printf("  FAIL: %s\n", what);
    ++fails;
}

Vec2 raw(int32_t x, int32_t y) { return {fix32::from_raw(x), fix32::from_raw(y)}; }

constexpr int32_t ONE = fix32::ONE;
constexpr int32_t LOW = std::numeric_limits<int32_t>::min();
constexpr int32_t HIGH = std::numeric_limits<int32_t>::max();

bool empty(const render::Quad& q) {
    return q.x == 0 && q.y == 0 && q.w == 0 && q.h == 0 && q.tw == 0 && q.th == 0 && q.dx == 1 && q.dy == 0;
}

void test_place() {
    render::Quad q;
    check(place_quad(raw(ONE * 10, ONE * 20), raw(ONE * 4, ONE * 3), raw(0, -ONE), q), "a quarter turn is placed");
    check(q.x == 6 && q.y == 17 && q.w == 8 && q.h == 6 && q.dx == 0 && q.dy == -1,
          "the rect stays upright around the center and the direction goes along");
}

void test_every_turn() {
    uint32_t refused = 0;
    for (int32_t t = 0; t < ONE; ++t) {
        const framework::Rot r = framework::rotation(fix32::from_raw(t));
        render::Quad q;
        if (!place_quad({}, raw(ONE, ONE), {r.c, r.s}, q)) ++refused;
    }
    check(refused == 0, "every direction made by rotation() is a unit one");
}

void test_every_short_line() {
    uint32_t refused = 0;
    for (int32_t y = -40; y <= 40; ++y) {
        for (int32_t x = -40; x <= 40; ++x) {
            Vec2 dir;
            if (framework::normalize(raw(x, y), dir).raw <= 0) continue;
            render::Quad q;
            if (!place_quad({}, raw(ONE, ONE), dir, q)) ++refused;
        }
    }
    check(refused == 0, "every direction made by normalize() is a unit one");
}

void test_bad_directions() {
    const Vec2 bad[] = {raw(0, 0), raw(ONE * 2, 0), raw(ONE / 2, 0), raw(ONE, ONE), raw(ONE + 128, 0),
                        raw(ONE - 128, 0), raw(LOW, LOW), raw(HIGH, HIGH), raw(0, LOW)};
    for (const Vec2 dir : bad) {
        Sprite storage[2];
        uint64_t keys[2];
        Batch batch[1];
        SpriteList list(storage, keys, 2);
        Sprite s;
        s.half = raw(ONE, ONE);
        list.push(s);
        s.dir = dir;
        list.push(s);
        const TextureSize size{4, 4};
        render::Quad quads[2];
        render::QuadRun runs[1];
        const QuadStats st =
            layer_quads(list, {batch, list.build(batch, 1)}, framework::tilemap::VisualMap{}, {&size, 1}, quads, runs);
        check(st.quads == 2 && st.rejected == 1 && quads[0].w == 2 && empty(quads[1]),
              "a sprite with a bad direction is counted and stays empty");
        const DebugQuad overlay[2] = {{{}, raw(ONE, ONE), dir}, {{}, raw(ONE, ONE)}};
        const DebugQuadStats dt = debug_quads(overlay, quads);
        check(dt.quads == 2 && dt.rejected == 1 && empty(quads[0]) && quads[1].w == 2,
              "an overlay quad with a bad direction is counted and stays empty");
    }
}

} // namespace

int main() {
    std::printf("quad place: center, half and direction to a backend quad\n");
    test_place();
    test_every_turn();
    test_every_short_line();
    test_bad_directions();
    std::printf("framework-quad-place: %s\n", fails == 0 ? "PASS" : "FAIL");
    return fails == 0 ? 0 : 1;
}
