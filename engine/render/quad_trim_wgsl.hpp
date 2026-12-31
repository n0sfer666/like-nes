#pragma once

namespace render {

inline constexpr const char* QUAD_WHOLE_WGSL = R"(
fn place_corner(vi: u32, src: vec4<f32>, flip: u32) -> vec2<f32> {
    return quad_corner(vi);
}
)";

inline constexpr const char* QUAD_TRIM_WGSL = R"(
struct Trim { cell: vec4<f32>, texture: vec4<u32>, points: array<vec2<f32>, 16> };
@group(1) @binding(0) var<storage, read> trims: array<Trim>;

fn trimmed(src: vec4<f32>, id: u32) -> bool {
    if (id == 0u || id > arrayLength(&trims)) { return false; }
    return all(trims[id - 1u].cell == src);
}

fn place_corner(vi: u32, src: vec4<f32>, flip: u32) -> vec2<f32> {
    let id = flip >> 16u;
    if (!trimmed(src, id)) {
        if (vi >= 6u) { return vec2<f32>(1.0, 1.0); }
        return quad_corner(vi);
    }
    var c = trims[id - 1u].points[vi / 3u + vi % 3u] / src.zw;
    if ((flip & 1u) != 0u) { c = c.yx; }
    if ((flip & 2u) != 0u) { c.y = 1.0 - c.y; }
    if ((flip & 4u) != 0u) { c.x = 1.0 - c.x; }
    return c;
}
)";

} // namespace render
