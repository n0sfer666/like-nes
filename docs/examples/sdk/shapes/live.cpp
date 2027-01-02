#include "live.hpp"

#include <array>

#include "field_make.hpp"
#include "scene.hpp"

bool Live::add_wake(render::RibbonList& list, render::DrawList& draws, render::Point ship) {
    // docs:begin(wake)
    if (!wake_.add_point(ship)) return false;
    const render::RibbonStyle style = {.fill = render::paint_solid(SKY), .width = 8, .dash = {6, 3}};
    return list.push(draws, BACK, wake_.path(), {.at = {390, 16}}, style);
    // docs:end(wake)
}

bool Live::add_cord(render::RibbonList& list, render::DrawList& draws, float sag) {
    // docs:begin(cord)
    std::array<render::Point, 9> points;
    for (uint32_t i = 0; i < points.size(); ++i) {
        const float t = static_cast<float>(i) / 8;
        points[i] = {48 * t, sag * 4 * t * (1 - t)};
    }
    if (!cord_.set_points(points)) return false;
    const render::RibbonStyle style = {.fill = render::paint_solid(ROSE), .width = 6, .join = render::RibbonJoin::Round};
    return list.push(draws, BACK, cord_.path(), {.at = {392, 36}}, style);
    // docs:end(cord)
}

bool Live::fill(render::RibbonList& list, render::DrawList& draws, uint32_t frame) {
    const float time = static_cast<float>(frame);
    return add_wake(list, draws, {6 * time, 0}) && add_cord(list, draws, 2 * time);
}
