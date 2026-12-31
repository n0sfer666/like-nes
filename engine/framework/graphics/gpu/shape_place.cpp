#include "shape_place.hpp"

namespace framework::graphics {
namespace {

float real(fix32 v) { return static_cast<float>(v.raw) / static_cast<float>(fix32::ONE); }

} // namespace

render::ShapePlace place_shape(Vec2 at, Vec2 dir, fix32 scale, const Viewport& view, Vec2 center) {
    const Vec2 screen = world_to_screen(view, center, at);
    return {{real(screen.x), real(screen.y)}, {real(dir.x), real(dir.y)}, real(scale) * real(viewport_scale(view))};
}

} // namespace framework::graphics
