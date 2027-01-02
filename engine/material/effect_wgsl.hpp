#pragma once

namespace mat::detail {

inline constexpr const char* EFFECT_VERTEX_WGSL = R"(
struct QuadScreen { size: vec2<f32>, pad: vec2<f32> };
@group(0) @binding(0) var<uniform> quad_screen: QuadScreen;
@group(0) @binding(1) var quad_atlas: texture_2d<f32>;
@group(1) @binding(0) var quad_aux: texture_2d<f32>;

struct QuadIn {
    @builtin(vertex_index) vi: u32,
    @location(0) rect: vec4<f32>,
    @location(1) src: vec4<f32>,
    @location(2) rgba: u32,
    @location(3) flip: u32,
    @location(4) dir: vec2<f32>,
    @location(5) p0: vec4<f32>,
    @location(6) p1: vec4<f32>,
};
struct QuadOut {
    @builtin(position) pos: vec4<f32>,
    @location(0) texel: vec2<f32>,
    @location(1) @interpolate(flat) cell: vec4<f32>,
    @location(2) @interpolate(flat) tint: vec4<f32>,
    @location(3) @interpolate(flat) p0: vec4<f32>,
    @location(4) @interpolate(flat) p1: vec4<f32>,
    @location(5) @interpolate(flat) axes: vec4<f32>,
    @location(6) @interpolate(flat) middle: vec4<f32>,
};

@vertex fn quad_vertex(in: QuadIn) -> QuadOut {
    let c = quad_corner(in.vi);
    var o: QuadOut;
    o.pos = quad_position(in.rect, in.dir, c, quad_screen.size);
    o.texel = quad_texel(in.src, in.flip, c);
    o.cell = in.src;
    o.tint = quad_tint(in.rgba);
    o.p0 = in.p0;
    o.p1 = in.p1;
    let map = quad_map(in.rect, in.src, in.flip, in.dir);
    o.axes = map.axes;
    o.middle = map.middle;
    return o;
}
)";

inline constexpr const char* EFFECT_SPRITE_WGSL = R"(
struct Sprite {
    texel: vec2<f32>,
    cell: vec4<f32>,
    tint: vec4<f32>,
    p0: vec4<f32>,
    p1: vec4<f32>,
    path: vec2<f32>,
};

fn quad_sprite(in: QuadOut) -> Sprite {
    let texel = quad_pixel_texel(in.pos.xy, in.axes, in.middle, in.texel);
    return Sprite(quad_cell_texel(in.cell, texel), in.cell, in.tint, in.p0, in.p1, vec2<f32>(0.0));
}

fn sprite_at(s: Sprite, offset: vec2<f32>) -> vec4<f32> {
    let t = s.texel + offset;
    if (any(t < s.cell.xy) || any(t >= s.cell.xy + s.cell.zw)) { return vec4<f32>(0.0); }
    let c = textureLoad(quad_atlas, vec2<i32>(floor(t)), 0);
    return vec4<f32>(quad_decode(c.rgb), c.a);
}

fn sprite_color(s: Sprite) -> vec4<f32> {
    let c = sprite_at(s, vec2<f32>(0.0));
    return vec4<f32>(c.rgb * to_linear(s.tint.rgb), c.a) * s.tint.a;
}

fn aux_at(s: Sprite) -> vec4<f32> {
    let t = vec2<u32>(s.texel - s.cell.xy) % textureDimensions(quad_aux);
    return textureLoad(quad_aux, vec2<i32>(t), 0);
}
)";

inline constexpr const char* EFFECT_RESULT_WGSL = R"(
fn quad_result(c: vec4<f32>) -> vec4<f32> {
    let a = clamp(c.a, 0.0, 1.0);
    if (a == 0.0) { return vec4<f32>(0.0); }
    return vec4<f32>(quad_encode(clamp(c.rgb / a, vec3<f32>(0.0), vec3<f32>(1.0))) * a, a);
}
)";

inline constexpr const char* EFFECT_SRGB_WGSL = R"(
fn quad_decode(c: vec3<f32>) -> vec3<f32> { return c; }
fn quad_encode(c: vec3<f32>) -> vec3<f32> { return c; }
)";

inline constexpr const char* EFFECT_UNORM_WGSL = R"(
fn quad_decode(c: vec3<f32>) -> vec3<f32> { return to_linear(c); }
fn quad_encode(c: vec3<f32>) -> vec3<f32> { return to_srgb(c); }
)";

} // namespace mat::detail
