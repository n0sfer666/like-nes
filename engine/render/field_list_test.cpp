#include <cmath>
#include <cstdint>
#include <cstdio>
#include <limits>
#include <numbers>
#include <vector>

#include "field_list.hpp"
#include "field_make.hpp"
#include "field_shape.hpp"

namespace {

using namespace render;

constexpr float PI = std::numbers::pi_v<float>;
constexpr float NONE = std::numeric_limits<float>::quiet_NaN();
constexpr float ENDLESS = std::numeric_limits<float>::infinity();

int fails = 0;

void check(bool ok, const char* what) {
    if (ok) return;
    std::printf("  FAIL: %s\n", what);
    ++fails;
}

bool near(float a, float b) { return std::abs(a - b) < 1e-3f; }

struct Frame {
    explicit Frame(uint32_t cell_room = 32, uint32_t shape_room = 8, uint32_t draw_room = 8)
        : cells(cell_room), shapes(shape_room), items(draw_room), keys(draw_room), draws(items, keys),
          list(cells, shapes) {}
    std::vector<FieldCell> cells;
    std::vector<ShapeInstance> shapes;
    std::vector<DrawItem> items;
    std::vector<uint64_t> keys;
    DrawList draws;
    FieldList list;

    bool push(std::span<const Field> fields, const ShapePlace& place = {}, const ShapeStyle& style = {}) {
        return list.push(draws, 0, fields, place, style);
    }
    bool push(const Field& field, const ShapePlace& place = {}, const ShapeStyle& style = {}) {
        return list.push(draws, 0, field, place, style);
    }
    bool untouched() const { return list.cells().empty() && list.shapes().empty() && draws.count() == 0; }
};

void test_refused_fields() {
    const Field bad[] = {
        field_circle({}, 0), field_circle({}, -1), field_circle({}, NONE), field_circle({ENDLESS, 0}, 1),
        field_ellipse({}, 4, 0), field_ellipse({}, 4, 3, {2, 0}), field_ring({}, 5, 5), field_ring({}, -1, 5),
        field_ring({}, 6, 5), field_arc({}, 5, 0, {1, 0}, 1), field_arc({}, 5, 1, {1, 0}, -0.1f),
        field_arc({}, 5, 1, {0, 0}, 1), field_arc({}, 5, 1, {1, 0}, NONE), field_sector({}, 5, {1, 0}, 0),
        field_sector({}, 0, {1, 0}, 1), field_capsule({}, {4, 0}, 0), field_capsule({}, {NONE, 0}, 1),
        field_rect({}, 0, 1), field_rect({}, 1, 1, {1, 1}), field_round_rect({}, 4, 3, 3.5f),
        field_round_rect({}, 4, 3, -1), field_polygon({}, 4, 2), field_polygon({}, 0, 5)};
    Frame f;
    uint32_t taken = 0;
    for (const Field& field : bad) taken += f.push(field) ? 1u : 0u;
    check(taken == 0 && f.untouched(), "a field without a size or a direction is refused");
    check(f.list.rejected() == std::size(bad) && f.list.dropped() == 0, "and every refusal is counted");
}

void test_edge_fields() {
    const Field good[] = {field_arc({}, 5, 1, {0, 1}, 0), field_capsule({3, 3}, {3, 3}, 1), field_ring({}, 0, 5),
                          field_round_rect({}, 4, 3, 3), field_round_rect({}, 4, 3, 0), field_polygon({}, 4, 3)};
    Frame f;
    uint32_t taken = 0;
    for (const Field& field : good) taken += f.push(field) ? 1u : 0u;
    check(taken == std::size(good), "degenerate but drawable fields are taken");
    check(field_arc({}, 5, 1, {1, 0}, PI).kind == FieldKind::Ring &&
              field_sector({}, 5, {1, 0}, 4).kind == FieldKind::Circle,
          "a full turn becomes a ring or a circle");
    const Field blob = field_arc({}, 5, 12, {1, 0}, PI);
    check(blob.kind == FieldKind::Circle && near(blob.size[0], 11), "a full turn wider than its radius is a disc");
    check(!field_valid(field_arc({}, 0, 12, {1, 0}, PI)) && !field_valid(field_arc({}, 5, 0, {1, 0}, PI)),
          "a full turn without a radius or a width is still refused");
}

void test_refused_style() {
    const Field dot = field_circle({}, 5);
    Frame f;
    uint32_t taken = 0, tried = 0;
    const ShapePlace places[] = {{{}, {1, 0}, 0}, {{}, {1, 0}, -1}, {{}, {0.5f, 0}, 1}, {{NONE, 0}, {1, 0}, 1},
                                 {{}, {1, 0}, ENDLESS}};
    for (const ShapePlace& place : places) taken += (++tried, f.push(dot, place)) ? 1u : 0u;
    const ShapeStyle styles[] = {{.fill = paint_none()},
                                 {.stroke = -1},
                                 {.stroke = NONE},
                                 {.merge = -1},
                                 {.fill = paint_gradient({1, 1}, 0, {1, 1}, 0)},
                                 {.fill = paint_gradient({NONE, 1}, 0, {1, 1}, 0)},
                                 {.fill = paint_texture(0, 0, 0, 0, 4, 0, 0, 4, 4)},
                                 {.fill = paint_texture(0, 0, 0, 4, 4, 0, 0, 0, 4)},
                                 {.fill = paint_texture(0, 0, 0, 4, 4, -1, 0, 4, 4)},
                                 {.fill = paint_texture(ANY_TEXTURE, 0, 0, 4, 4, 0, 0, 4, 4)}};
    for (const ShapeStyle& style : styles) taken += (++tried, f.push(dot, {}, style)) ? 1u : 0u;
    check(taken == 0 && f.untouched() && f.list.rejected() == tried,
          "a place or a paint that means nothing is refused");
    check(f.push(dot, {}, {.fill = paint_none(), .stroke = 1}), "an outline alone is a shape");
}

void test_group_limit() {
    const std::vector<Field> many(MAX_SHAPE_FIELDS + 1, field_circle({}, 3));
    Frame f(40);
    check(!f.push(many) && !f.push(std::span<const Field>{}) && f.list.rejected() == 2, "seventeen fields or none");
    check(f.push(std::span(many).first(MAX_SHAPE_FIELDS)) && f.list.cells().size() == MAX_SHAPE_FIELDS,
          "sixteen fields are one shape");
    std::vector<Field> last_bad(3, field_circle({}, 3));
    last_bad.back() = field_circle({}, 0);
    check(!f.push(last_bad) && f.list.cells().size() == MAX_SHAPE_FIELDS && f.list.shapes().size() == 1,
          "one bad field refuses the whole group");
}

void test_overflow() {
    const Field pair[] = {field_circle({}, 3), field_circle({}, 4)};
    Frame cells(3);
    check(cells.push(pair) && !cells.push(pair) && cells.list.dropped() == 1 && cells.push(pair[0]),
          "a group that does not fit leaves room for a smaller one");
    Frame shapes(8, 1);
    check(shapes.push(pair) && !shapes.push(pair) && shapes.list.dropped() == 1, "no room for a shape");
    Frame draws(8, 8, 1);
    check(draws.push(pair) && !draws.push(pair) && draws.draws.dropped() == 1, "no room in the draw list");
    check(draws.list.shapes().size() == 1 && draws.list.cells().size() == 2, "a shape that is not drawn takes nothing");
    draws.list.clear();
    check(draws.untouched() == false && draws.list.cells().empty() && draws.list.dropped() == 0, "clear starts over");
}

void test_bounds() {
    Frame f;
    f.push(field_circle({3, -2}, 5), {{100, 50}, {0, 1}, 2});
    const float* b = f.list.shapes()[0].bounds;
    check(near(b[0], -2.5f) && near(b[1], -7.5f) && near(b[2], 8.5f) && near(b[3], 3.5f),
          "a circle is wrapped with one screen pixel around");
    f.push(field_sector({}, 10, {1, 0}, PI / 6));
    b = f.list.shapes()[1].bounds;
    check(near(b[0], -1) && near(b[1], -6) && near(b[2], 11) && near(b[3], 6), "a sector is wrapped tightly");
    f.push(field_rect({}, 4, 2, {0, 1}));
    b = f.list.shapes()[2].bounds;
    check(near(b[2], 3) && near(b[3], 5), "a turned box");
    f.push(field_ellipse({}, 10, 6, {0.6f, 0.8f}));
    b = f.list.shapes()[3].bounds;
    check(near(b[2], std::hypot(6.0f, 4.8f) + 1) && near(b[3], std::hypot(8.0f, 3.6f) + 1), "a turned ellipse");
    check(f.list.shapes()[2].first == 2, "a shape knows its first field");
    const Field pair[] = {field_circle({-3, 0}, 4), field_circle({3, 0}, 4)};
    f.push(pair, {}, {.merge = 6});
    b = f.list.shapes()[4].bounds;
    const FieldBounds live = field_bounds(pair, 6);
    check(near(b[0], live.min_x - 1) && near(b[1], live.min_y - 1) && near(b[2], live.max_x + 1) &&
              near(b[3], live.max_y + 1) && live.min_y < -4,
          "the box of a live shape is what it is wrapped in, merge included");
}

void test_thin() {
    Frame f;
    f.push(field_circle({}, 0.1f), {{}, {1, 0}, 2}, {.stroke = 0.125f});
    const FieldCell& dot = f.list.cells()[0];
    const ShapeInstance& s = f.list.shapes()[0];
    check(near(dot.size[0], 0.25f) && near(dot.fade, 0.16f), "a dot thinner than a pixel trades size for opacity");
    check(near(s.stroke, 0.5f) && near(s.stroke_fade, 0.25f), "so does a stroke");
    f.push(field_capsule({-9, 0}, {9, 0}, 0.25f));
    check(near(f.list.cells()[1].size[1], 0.5f) && near(f.list.cells()[1].fade, 0.5f), "and a line");
    f.push(field_circle({}, 0.5f), {}, {.stroke = 1});
    check(f.list.cells()[2].fade == 1 && f.list.shapes()[2].stroke_fade == 1, "one whole pixel stays opaque");
    const float point = field_cell(field_circle({}, 0.1f), 1).fade;
    check(near(field_cell(field_capsule({}, {}, 0.1f), 1).fade, point), "a line shrunk to a point is that point");
    check(near(field_cell(field_arc({}, 9, 0.2f, {1, 0}, 0), 1).fade, point), "so is an arc of no angle");
    const float speck = field_cell(field_ring({}, 0, 0.1f), 1).fade;
    check(speck > point / 2 && speck < point * 2, "and a ring of a tenth of a pixel is no brighter than twice that");
    check(near(field_cell(field_arc({}, 0.05f, 0.1f, {1, 0}, 3.1f), 1).fade, speck), "nearly closed arcs join it");
    check(near(field_cell(field_ring({}, 8.9f, 9.1f), 1).fade, 0.2f), "a wide thin ring fades by its width alone");
}

} // namespace

int main() {
    std::printf("field list: refusals, room, bounds and thin shapes\n");
    test_refused_fields();
    test_edge_fields();
    test_refused_style();
    test_group_limit();
    test_overflow();
    test_bounds();
    test_thin();
    std::printf("render-field-list: %s\n", fails == 0 ? "PASS" : "FAIL");
    return fails == 0 ? 0 : 1;
}
