#include "scene.hpp"

#include "field_make.hpp"
#include "game_pass.hpp"

namespace {

bool add_circle(Lists& lists) {
    // docs:begin(field)
    const render::ShapeStyle style = {
        .fill = render::paint_solid(SKY), .stroke = 4, .stroke_rgba = WHITE};
    return lists.fields.push(lists.draws, BACK, render::field_circle({}, 20), {.at = {32, 32}}, style);
    // docs:end(field)
}

bool add_drops(Lists& lists) {
    // docs:begin(merge)
    const render::Field drops[] = {render::field_circle({-13, 0}, 12), render::field_circle({13, 0}, 12)};
    const render::ShapeStyle style = {.fill = render::paint_solid(ROSE), .merge = 16};
    return lists.fields.push(lists.draws, BACK, drops, {.at = {96, 32}}, style);
    // docs:end(merge)
}

bool add_badge(Lists& lists, const Screen& screen) {
    const render::ShapeStyle disk = {.fill = render::paint_solid(LEAF)};
    if (!lists.fields.push(lists.draws, BACK, render::field_circle({}, 16), {.at = {160, 32}}, disk)) return false;
    // docs:begin(badge)
    const uint32_t badge = screen.shapes.index_of("badge");
    const framework::graphics::ShapeRow* row = screen.shapes.shape(badge).row;
    if (!row) return false;
    const framework::graphics::Look look = screen.recipes.look(row->recipe, framework::graphics::shape_box(*row));
    return lists.meshes.push(lists.draws, FRONT, badge, {.at = {160, 32}}, look.fill, look.soft, look.material);
    // docs:end(badge)
}

bool add_wave(Lists& lists, uint32_t wave) {
    const render::ShapeStyle bar = {.fill = render::paint_solid(SKY)};
    const render::ShapeStyle line = {.fill = render::paint_solid(WHITE)};
    const render::ShapePlace middle = {.at = {224, 32}};
    // docs:begin(layers)
    return lists.fields.push(lists.draws, BACK, render::field_rect({}, 8, 32), middle, bar) &&
           render::push_pass(lists.draws, WAVE, wave) &&
           lists.fields.push(lists.draws, ABOVE, render::field_rect({}, 2, 32), middle, line);
    // docs:end(layers)
}

} // namespace

bool fill(Lists& lists, const Screen& screen, uint32_t wave) {
    lists.draws.clear();
    lists.fields.clear();
    lists.meshes.clear();
    return add_circle(lists) && add_drops(lists) && add_badge(lists, screen) && add_wave(lists, wave);
}

std::span<const render::DrawRun> close(Lists& lists, Screen& screen) {
    // docs:begin(close)
    const uint32_t count = lists.draws.build(lists.runs);
    if (!screen.fields.upload(lists.fields, lists.draws, screen.quads, WIDTH, HEIGHT)) return {};
    if (!screen.meshes.upload(lists.meshes, lists.draws, screen.quads, WIDTH, HEIGHT)) return {};
    return std::span<const render::DrawRun>(lists.runs).first(count);
    // docs:end(close)
}
