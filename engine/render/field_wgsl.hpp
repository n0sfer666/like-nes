#pragma once

namespace render {

inline constexpr const char* FIELD_DISTANCE_WGSL = R"(
struct Cell { at: vec2<f32>, dir: vec2<f32>, a: vec2<f32>, b: vec2<f32>, kind: u32, fade: f32 };

fn box_distance(p: vec2<f32>, half: vec2<f32>) -> f32 {
    let q = abs(p) - half;
    return length(max(q, vec2<f32>(0.0))) + min(max(q.x, q.y), 0.0);
}

fn ellipse_distance(at: vec2<f32>, half: vec2<f32>) -> f32 {
    let p = abs(at);
    let focal = vec2<f32>(half.x * half.x - half.y * half.y, half.y * half.y - half.x * half.x) / half;
    var t = vec2<f32>(0.70710678, 0.70710678);
    for (var i = 0; i < 5; i++) {
        let e = focal * t * t * t;
        let q = p - e;
        let arm = half * t - e;
        let reach = max(length(q), 1e-6);
        let change = dot(half * t - p, arm + q) / ((length(arm) + reach) * reach);
        let next = clamp((p + q * change) / half, vec2<f32>(0.0), vec2<f32>(1.0));
        t = next / max(length(next), 1e-6);
    }
    let unit = p / half;
    return length(p - half * t) * select(-1.0, 1.0, dot(unit, unit) > 1.0);
}

fn arc_distance(p: vec2<f32>, radius: f32, width: f32, edge: vec2<f32>) -> f32 {
    if (edge.y * p.x > edge.x * p.y) { return length(p - edge * radius) - width; }
    return abs(length(p) - radius) - width;
}

fn sector_distance(p: vec2<f32>, radius: f32, edge: vec2<f32>) -> f32 {
    let side = length(p - edge * clamp(dot(p, edge), 0.0, radius));
    return max(length(p) - radius, select(-side, side, edge.y * p.x > edge.x * p.y));
}

fn polygon_distance(p: vec2<f32>, radius: f32, half: f32, edge: vec2<f32>) -> f32 {
    let reach = length(p);
    if (reach == 0.0) { return -radius * edge.y; }
    let angle = atan2(p.y, p.x);
    let turn = angle - 2.0 * half * floor(angle / (2.0 * half)) - half;
    var q = reach * vec2<f32>(cos(turn), abs(sin(turn))) - radius * edge.yx;
    q.y += clamp(-q.y, 0.0, radius * edge.x);
    return length(q) * select(-1.0, 1.0, q.x > 0.0);
}

fn cell_distance(c: Cell, local: vec2<f32>) -> f32 {
    let offset = local - c.at;
    let p = vec2<f32>(dot(offset, c.dir), dot(offset, vec2<f32>(-c.dir.y, c.dir.x)));
    switch (c.kind) {
        case 1u: { return ellipse_distance(p, c.a); }
        case 2u: { return abs(length(p) - c.a.x) - c.a.y; }
        case 3u: { return arc_distance(vec2<f32>(abs(p.y), p.x), c.a.x, c.a.y, c.b); }
        case 4u: { return sector_distance(vec2<f32>(abs(p.y), p.x), c.a.x, vec2<f32>(c.a.y, c.b.x)); }
        case 5u: { return length(vec2<f32>(max(abs(p.x) - c.a.x, 0.0), p.y)) - c.a.y; }
        case 6u: { return box_distance(p, c.a); }
        case 7u: { return box_distance(p, c.a - vec2<f32>(c.b.x)) - c.b.x; }
        case 8u: { return polygon_distance(p, c.a.x, c.a.y, c.b); }
        default: { return length(p) - c.a.x; }
    }
}
)";

inline constexpr const char* FIELD_SHAPE_WGSL = R"(
struct Screen { size: vec2<f32>, pad: vec2<f32> };
@group(0) @binding(1) var atlas: texture_2d<f32>;
@group(1) @binding(0) var<uniform> screen: Screen;
@group(1) @binding(1) var<storage, read> cells: array<Cell>;

struct ShapeIn {
    @builtin(vertex_index) vi: u32,
    @location(0) place: vec4<f32>,
    @location(1) bounds: vec4<f32>,
    @location(2) style: vec4<f32>,
    @location(3) range: vec4<u32>,
    @location(4) rgba: vec2<u32>,
    @location(5) axis: vec4<f32>,
    @location(6) texels: vec4<f32>,
};
struct ShapeOut {
    @builtin(position) pos: vec4<f32>,
    @location(0) local: vec2<f32>,
    @location(1) @interpolate(flat) style: vec4<f32>,
    @location(2) @interpolate(flat) range: vec4<u32>,
    @location(3) @interpolate(flat) rgba: vec2<u32>,
    @location(4) @interpolate(flat) axis: vec4<f32>,
    @location(5) @interpolate(flat) texels: vec4<f32>,
};

@vertex fn shape_vertex(in: ShapeIn) -> ShapeOut {
    var o: ShapeOut;
    o.local = mix(in.bounds.xy, in.bounds.zw, quad_corner(in.vi));
    let arm = o.local * in.style.x;
    let dir = in.place.zw;
    let p = in.place.xy + vec2<f32>(dir.x * arm.x - dir.y * arm.y, dir.y * arm.x + dir.x * arm.y);
    o.pos = vec4<f32>(p.x / screen.size.x * 2.0 - 1.0, 1.0 - p.y / screen.size.y * 2.0, 0.0, 1.0);
    o.style = in.style;
    o.range = in.range;
    o.rgba = in.rgba;
    o.axis = in.axis;
    o.texels = in.texels;
    return o;
}

fn merged(local: vec2<f32>, first: u32, count: u32, merge: f32) -> vec2<f32> {
    var all = vec2<f32>(cell_distance(cells[first], local), cells[first].fade);
    for (var i = 1u; i < count; i++) {
        let d = cell_distance(cells[first + i], local);
        let near = max(merge - abs(all.x - d), 0.0) / max(merge, 1e-20);
        let share = 0.5 * near * near;
        let weight = select(1.0 - share, share, all.x < d);
        all = vec2<f32>(min(all.x, d) - share * 0.5 * merge, mix(all.y, cells[first + i].fade, weight));
    }
    return all;
}

fn coverage(d: f32, soft: bool) -> f32 {
    return select(select(0.0, 1.0, d < 0.0), clamp(0.5 - d, 0.0, 1.0), soft);
}

fn straight_paint(rgba: u32) -> vec4<f32> {
    let c = quad_tint(rgba);
    return vec4<f32>(to_linear(c.rgb) * c.a, c.a);
}

fn texture_paint(in: ShapeOut) -> vec4<f32> {
    let at = in.texels.xy + (in.local - in.axis.xy) / in.axis.zw * in.texels.zw;
    let last = vec2<i32>(textureDimensions(atlas)) - vec2<i32>(1, 1);
    let texel = min(vec2<i32>(quad_cell_texel(in.texels, at)), last);
    let c = textureLoad(atlas, texel, 0);
    let tint = quad_tint(in.rgba.x);
    return vec4<f32>(quad_decode(c.rgb) * to_linear(tint.rgb), c.a) * tint.a;
}

fn fill_paint(in: ShapeOut) -> vec4<f32> {
    switch (in.range.z & 3u) {
        case 1u: { return straight_paint(in.rgba.x); }
        case 2u: {
            let along = in.axis.zw - in.axis.xy;
            let t = clamp(dot(in.local - in.axis.xy, along) / dot(along, along), 0.0, 1.0);
            return mix(straight_paint(in.rgba.x), straight_paint(in.rgba.y), t);
        }
        case 3u: { return texture_paint(in); }
        default: { return vec4<f32>(0.0); }
    }
}

fn grain(at: vec2<f32>) -> f32 {
    let p = vec2<u32>(at);
    let x = p.x ^ p.y;
    var order = 0u;
    for (var bit = 0u; bit < 3u; bit++) {
        order = order * 4u + ((x >> bit) & 1u) * 2u + ((p.y >> bit) & 1u);
    }
    return (f32(order) + 0.5) / 64.0 - 0.5;
}

@fragment fn shape_fragment(in: ShapeOut) -> @location(0) vec4<f32> {
    let field = merged(in.local, in.range.x, in.range.y, in.style.y);
    let d = field.x * in.style.x;
    let soft = (in.range.z & 4u) != 0u;
    let whole = coverage(d, soft);
    var edge = 0.0;
    if (in.style.z > 0.0) {
        edge = (whole - coverage(d + in.style.z * in.style.x, soft)) * in.style.w;
    }
    let line = straight_paint(in.range.w);
    let c = (line * edge + fill_paint(in) * (whole - edge * line.a)) * field.y;
    if ((in.range.z & 3u) != 2u) { return quad_result(c); }
    return shape_grain(c, grain(in.pos.xy) / 255.0);
}
)";

inline constexpr const char* FIELD_GRAIN_WGSL = R"(
fn shape_grain(c: vec4<f32>, noise: f32) -> vec4<f32> {
    if (c.a <= 0.0) { return vec4<f32>(0.0); }
    let straight = to_srgb(clamp(c.rgb / c.a, vec3<f32>(0.0), vec3<f32>(1.0)));
    let moved = to_linear(clamp(straight + noise, vec3<f32>(0.0), vec3<f32>(1.0)));
    return quad_result(vec4<f32>(moved * c.a, c.a));
}
)";

} // namespace render
