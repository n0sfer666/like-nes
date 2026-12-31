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

inline constexpr const char* QUAD_SOURCE_WGSL = R"(
fn quad_texel(src: vec4<f32>, flip: u32, corner: vec2<f32>) -> vec2<f32> {
    var q = corner;
    if ((flip & 2u) != 0u) { q.y = 1.0 - q.y; }
    if ((flip & 4u) != 0u) { q.x = 1.0 - q.x; }
    if ((flip & 1u) != 0u) { q = q.yx; }
    return src.xy + q * src.zw;
}

struct QuadMap { axes: vec4<f32>, middle: vec4<f32> };

fn quad_map(rect: vec4<f32>, src: vec4<f32>, flip: u32, dir: vec2<f32>) -> QuadMap {
    let at = quad_texel(src, flip, vec2<f32>(0.5, 0.5));
    let across = (quad_texel(src, flip, vec2<f32>(1.5, 0.5)) - at) / rect.z;
    let down = (quad_texel(src, flip, vec2<f32>(0.5, 1.5)) - at) / rect.w;
    let d = dir / dot(dir, dir);
    return QuadMap(vec4<f32>(across * d.x - down * d.y, across * d.y + down * d.x),
        vec4<f32>(rect.xy + rect.zw * 0.5, at));
}

fn quad_pixel_texel(pixel: vec2<f32>, axes: vec4<f32>, middle: vec4<f32>, near: vec2<f32>) -> vec2<f32> {
    let d = pixel - middle.xy + vec2<f32>(0.00390625, 0.00390625);
    let own = middle.zw + axes.xy * d.x + axes.zw * d.y;
    let slack = (abs(axes.xy) + abs(axes.zw)) * 0.125;
    return select(near + (axes.xy + axes.zw) * 0.00390625, own, all(abs(own - near) <= slack));
}

fn quad_cell_texel(src: vec4<f32>, texel: vec2<f32>) -> vec2<f32> {
    return clamp(floor(texel), src.xy, src.xy + src.zw - vec2<f32>(1.0, 1.0));
}

fn quad_tint(rgba: u32) -> vec4<f32> {
    return unpack4x8unorm(rgba).wzyx;
}

fn to_linear(c: vec3<f32>) -> vec3<f32> {
    return select(pow((c + 0.055) / 1.055, vec3<f32>(2.4)), c / 12.92, c <= vec3<f32>(0.04045));
}

fn to_srgb(c: vec3<f32>) -> vec3<f32> {
    return select(1.055 * pow(c, vec3<f32>(1.0 / 2.4)) - 0.055, c * 12.92, c <= vec3<f32>(0.0031308));
}
)";

} // namespace render
