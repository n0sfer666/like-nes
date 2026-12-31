#pragma once

namespace render {

inline constexpr const char* SHAPE_SCREEN_WGSL = R"(
struct ShapeScreen { size: vec2<f32>, pad: vec2<f32> };
@group(0) @binding(1) var shape_atlas: texture_2d<f32>;
@group(1) @binding(0) var<uniform> shape_screen: ShapeScreen;

fn shape_position(place: vec4<f32>, scale: f32, local: vec2<f32>) -> vec4<f32> {
    let arm = local * scale;
    let dir = place.zw;
    let p = place.xy + vec2<f32>(dir.x * arm.x - dir.y * arm.y, dir.y * arm.x + dir.x * arm.y);
    return vec4<f32>(p.x / shape_screen.size.x * 2.0 - 1.0, 1.0 - p.y / shape_screen.size.y * 2.0, 0.0, 1.0);
}
)";

inline constexpr const char* SHAPE_PAINT_WGSL = R"(
struct ShapePaint { flags: u32, rgba: vec2<u32>, axis: vec4<f32>, texels: vec4<f32> };

fn shape_soft(flags: u32) -> bool { return (flags & 4u) != 0u; }

fn shape_coverage(d: f32, soft: bool) -> f32 {
    return select(select(0.0, 1.0, d < 0.0), clamp(0.5 - d, 0.0, 1.0), soft);
}

fn shape_straight(rgba: u32) -> vec4<f32> {
    let c = quad_tint(rgba);
    return vec4<f32>(to_linear(c.rgb) * c.a, c.a);
}

fn shape_texel(p: ShapePaint, local: vec2<f32>) -> vec2<f32> {
    return p.texels.xy + (local - p.axis.xy) / p.axis.zw * p.texels.zw;
}

fn shape_load(cell: vec4<f32>, at: vec2<f32>) -> vec4<f32> {
    let last = vec2<i32>(textureDimensions(shape_atlas)) - vec2<i32>(1, 1);
    let texel = min(vec2<i32>(quad_cell_texel(cell, at)), last);
    let c = textureLoad(shape_atlas, texel, 0);
    return vec4<f32>(quad_decode(c.rgb), c.a);
}

fn shape_texture(p: ShapePaint, local: vec2<f32>) -> vec4<f32> {
    let c = shape_load(p.texels, shape_texel(p, local));
    let tint = quad_tint(p.rgba.x);
    return vec4<f32>(c.rgb * to_linear(tint.rgb), c.a) * tint.a;
}

fn shape_fill(p: ShapePaint, local: vec2<f32>) -> vec4<f32> {
    switch (p.flags & 3u) {
        case 1u: { return shape_straight(p.rgba.x); }
        case 2u: {
            let along = p.axis.zw - p.axis.xy;
            let t = clamp(dot(local - p.axis.xy, along) / dot(along, along), 0.0, 1.0);
            return mix(shape_straight(p.rgba.x), shape_straight(p.rgba.y), t);
        }
        case 3u: { return shape_texture(p, local); }
        default: { return vec4<f32>(0.0); }
    }
}
)";

inline constexpr const char* SHAPE_GRAIN_WGSL = R"(
fn shape_noise(at: vec2<f32>) -> f32 {
    let p = vec2<u32>(at);
    let x = p.x ^ p.y;
    var order = 0u;
    for (var bit = 0u; bit < 3u; bit++) {
        order = order * 4u + ((x >> bit) & 1u) * 2u + ((p.y >> bit) & 1u);
    }
    return (f32(order) + 0.5) / 64.0 - 0.5;
}

fn shape_grain(c: vec4<f32>, noise: f32) -> vec4<f32> {
    if (c.a <= 0.0) { return vec4<f32>(0.0); }
    let straight = to_srgb(clamp(c.rgb / c.a, vec3<f32>(0.0), vec3<f32>(1.0)));
    let moved = to_linear(clamp(straight + noise, vec3<f32>(0.0), vec3<f32>(1.0)));
    return quad_result(vec4<f32>(moved * c.a, c.a));
}

fn shape_result(c: vec4<f32>, flags: u32, at: vec2<f32>) -> vec4<f32> {
    if ((flags & 3u) != 2u) { return quad_result(c); }
    return shape_grain(c, shape_noise(at) / 255.0);
}
)";

} // namespace render
