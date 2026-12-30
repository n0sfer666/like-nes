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
    o.pos = shape_position(in.place, in.style.x, o.local);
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

@fragment fn shape_fragment(in: ShapeOut) -> @location(0) vec4<f32> {
    let field = merged(in.local, in.range.x, in.range.y, in.style.y);
    let d = field.x * in.style.x;
    let soft = shape_soft(in.range.z);
    let whole = coverage(d, soft);
    var edge = 0.0;
    if (in.style.z > 0.0) {
        edge = (whole - coverage(d + in.style.z * in.style.x, soft)) * in.style.w;
    }
    let line = straight_paint(in.range.w);
    let fill = fill_paint(Paint(in.range.z, in.rgba, in.axis, in.texels), in.local);
    let c = (line * edge + fill * (whole - edge * line.a)) * field.y;
    return shape_result(c, in.range.z, in.pos.xy);
}
)";

} // namespace render
