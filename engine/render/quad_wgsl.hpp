#pragma once

namespace render {

inline constexpr const char* QUAD_PLACE_WGSL = R"(
fn quad_corner(vi: u32) -> vec2<f32> {
    var corners = array<vec2<f32>, 6>(vec2<f32>(0.0, 0.0), vec2<f32>(1.0, 0.0),
        vec2<f32>(0.0, 1.0), vec2<f32>(0.0, 1.0), vec2<f32>(1.0, 0.0), vec2<f32>(1.0, 1.0));
    return corners[vi];
}

fn quad_position(rect: vec4<f32>, dir: vec2<f32>, corner: vec2<f32>, screen: vec2<f32>) -> vec4<f32> {
    let arm = (corner - vec2<f32>(0.5, 0.5)) * rect.zw;
    let turn = dir.x - 1.0;
    let p = rect.xy + corner * rect.zw +
        vec2<f32>(turn * arm.x - dir.y * arm.y, dir.y * arm.x + turn * arm.y);
    return vec4<f32>(p.x / screen.x * 2.0 - 1.0, 1.0 - p.y / screen.y * 2.0, 0.0, 1.0);
}
)";

} // namespace render
