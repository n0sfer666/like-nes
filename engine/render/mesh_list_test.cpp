#include <cstdint>
#include <cstdio>
#include <limits>
#include <vector>

#include "field_make.hpp"
#include "mesh_list.hpp"

namespace {

using namespace render;

constexpr float NONE = std::numeric_limits<float>::quiet_NaN();
constexpr float ENDLESS = std::numeric_limits<float>::infinity();

int fails = 0;

void check(bool ok, const char* what) {
    if (ok) return;
    std::printf("  FAIL: %s\n", what);
    ++fails;
}

struct Frame {
    explicit Frame(uint32_t mesh_room = 8, uint32_t draw_room = 8)
        : instances(mesh_room), items(draw_room), keys(draw_room), draws(items, keys), list(instances) {}
    std::vector<MeshInstance> instances;
    std::vector<DrawItem> items;
    std::vector<uint64_t> keys;
    DrawList draws;
    MeshList list;

    bool push(uint32_t mesh, const ShapePlace& place, const ShapePaint& fill = paint_solid(0xffffffff)) {
        return list.push(draws, 0, mesh, place, fill);
    }
    bool untouched() const { return list.instances().empty() && draws.count() == 0; }
};

void test_refusals() {
    Frame f;
    const ShapePlace places[] = {{{NONE, 0}}, {{0, ENDLESS}}, {{}, {0, 0}}, {{}, {1, 1}}, {{}, {1, 0}, 0},
                                 {{}, {1, 0}, -1}, {{}, {1, 0}, NONE},
                                 {{}, {1, 0}, std::numeric_limits<float>::denorm_min()}};
    for (const ShapePlace& p : places) check(!f.push(0, p), "a broken place is refused");
    const ShapePaint paints[] = {paint_none(), paint_gradient({1, 1}, 0, {1, 1}, 0),
                                 paint_gradient({NONE, 1}, 0, {1, 1}, 0), paint_texture(0, 0, 0, 0, 4, 0, 0, 1, 1),
                                 paint_texture(ANY_TEXTURE, 0, 0, 4, 4, 0, 0, 1, 1)};
    for (const ShapePaint& p : paints) check(!f.push(0, {}, p), "a paint that cannot be drawn is refused");
    check(!f.push(NO_MESH, {}), "no mesh is refused");
    check(f.untouched() && f.list.rejected() == 14 && f.list.dropped() == 0, "a refusal leaves no trace");
}

void test_fields() {
    Frame f;
    ShapePaint paint = paint_texture(7, -1, -2, 3, 4, 5, 6, 8, 9, 0x11223344);
    check(f.list.push(f.draws, -3, 5, {{10, 20}, {0, 1}, 2}, paint, false), "a mesh is taken");
    check(f.push(6, {}, paint_gradient({1, 2}, 0xaabbccdd, {3, 4}, 0x01020304)), "and another one");
    const MeshInstance& m = f.list.instances()[0];
    check(m.place[0] == 10 && m.place[1] == 20 && m.place[2] == 0 && m.place[3] == 1 && m.scale == 2, "the place");
    check(m.axis[0] == -1 && m.axis[1] == -2 && m.axis[2] == 3 && m.axis[3] == 4, "the paint box");
    check(m.texels[0] == 5 && m.texels[1] == 6 && m.texels[2] == 8 && m.texels[3] == 9, "the texel box");
    check(m.rgba == 0x11223344 && m.mesh == 5 && m.flags == 3, "the tint, the mesh and a hard edge");
    const MeshInstance& g = f.list.instances()[1];
    check(g.rgba == 0xaabbccdd && g.rgba_end == 0x01020304 && g.flags == (2 | SHAPE_SOFT), "a soft gradient");
    const DrawItem& item = f.draws.drawn(0);
    check(item.kind == DrawKind::Meshes && item.layer == -3 && item.range.first == 0 && item.range.count == 1 &&
              item.range.texture == 7,
          "the draw names its texture and layer");
    DrawRun runs[2];
    check(f.draws.build(runs) == 1 && runs[0].range.count == 2 && runs[0].range.texture == 7,
          "another mesh and a plain paint do not break the run");
}

void test_room() {
    Frame small(1);
    check(small.push(0, {}) && !small.push(0, {}) && small.list.dropped() == 1 && small.draws.count() == 1,
          "a full list counts what it lost");
    small.list.clear();
    small.draws.clear();
    check(small.untouched() && small.list.dropped() == 0 && small.push(0, {}), "clear starts over");
    Frame narrow(4, 1);
    check(narrow.push(0, {}) && !narrow.push(1, {}), "a full draw list refuses the mesh");
    check(narrow.list.instances().size() == 1 && narrow.draws.dropped() == 1, "and no orphan instance is left");
}

} // namespace

int main() {
    std::printf("mesh list: refusals, packing and room\n");
    test_refusals();
    test_fields();
    test_room();
    std::printf("render-mesh-list: %s\n", fails == 0 ? "PASS" : "FAIL");
    return fails == 0 ? 0 : 1;
}
