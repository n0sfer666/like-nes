#pragma once

namespace render {

inline constexpr const char* FIELD_DISTANCE_WGSL = R"(
struct FieldCell { at: vec2<f32>, dir: vec2<f32>, a: vec2<f32>, b: vec2<f32>, kind: u32, fade: f32 };

fn field_box(p: vec2<f32>, half: vec2<f32>) -> f32 {
    let q = abs(p) - half;
    return length(max(q, vec2<f32>(0.0))) + min(max(q.x, q.y), 0.0);
}

fn field_ellipse(at: vec2<f32>, half: vec2<f32>) -> f32 {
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

fn field_arc(p: vec2<f32>, radius: f32, width: f32, edge: vec2<f32>) -> f32 {
    if (edge.y * p.x > edge.x * p.y) { return length(p - edge * radius) - width; }
    return abs(length(p) - radius) - width;
}

fn field_sector(p: vec2<f32>, radius: f32, edge: vec2<f32>) -> f32 {
    let side = length(p - edge * clamp(dot(p, edge), 0.0, radius));
    return max(length(p) - radius, select(-side, side, edge.y * p.x > edge.x * p.y));
}

fn field_polygon(p: vec2<f32>, radius: f32, half: f32, edge: vec2<f32>) -> f32 {
    let reach = length(p);
    if (reach == 0.0) { return -radius * edge.y; }
    let angle = atan2(p.y, p.x);
    let turn = angle - 2.0 * half * floor(angle / (2.0 * half)) - half;
    var q = reach * vec2<f32>(cos(turn), abs(sin(turn))) - radius * edge.yx;
    q.y += clamp(-q.y, 0.0, radius * edge.x);
    return length(q) * select(-1.0, 1.0, q.x > 0.0);
}

fn field_distance(c: FieldCell, local: vec2<f32>) -> f32 {
    let offset = local - c.at;
    let p = vec2<f32>(dot(offset, c.dir), dot(offset, vec2<f32>(-c.dir.y, c.dir.x)));
    switch (c.kind) {
        case 1u: { return field_ellipse(p, c.a); }
        case 2u: { return abs(length(p) - c.a.x) - c.a.y; }
        case 3u: { return field_arc(vec2<f32>(abs(p.y), p.x), c.a.x, c.a.y, c.b); }
        case 4u: { return field_sector(vec2<f32>(abs(p.y), p.x), c.a.x, vec2<f32>(c.a.y, c.b.x)); }
        case 5u: { return length(vec2<f32>(max(abs(p.x) - c.a.x, 0.0), p.y)) - c.a.y; }
        case 6u: { return field_box(p, c.a); }
        case 7u: { return field_box(p, c.a - vec2<f32>(c.b.x)) - c.b.x; }
        case 8u: { return field_polygon(p, c.a.x, c.a.y, c.b); }
        default: { return length(p) - c.a.x; }
    }
}
)";

inline constexpr const char* FIELD_SHAPE_WGSL = R"(
@group(1) @binding(1) var<storage, read> field_cells: array<FieldCell>;

struct FieldIn {
    @builtin(vertex_index) vi: u32,
    @location(0) place: vec4<f32>,
    @location(1) bounds: vec4<f32>,
    @location(2) style: vec4<f32>,
    @location(3) range: vec4<u32>,
    @location(4) rgba: vec2<u32>,
    @location(5) axis: vec4<f32>,
    @location(6) texels: vec4<f32>,
};
struct FieldOut {
    @builtin(position) pos: vec4<f32>,
    @location(0) local: vec2<f32>,
    @location(1) @interpolate(flat) style: vec4<f32>,
    @location(2) @interpolate(flat) range: vec4<u32>,
    @location(3) @interpolate(flat) rgba: vec2<u32>,
    @location(4) @interpolate(flat) axis: vec4<f32>,
    @location(5) @interpolate(flat) texels: vec4<f32>,
};

fn field_place(in: FieldIn) -> FieldOut {
    var o: FieldOut;
    o.local = mix(in.bounds.xy, in.bounds.zw, quad_corner(in.vi));
    o.pos = shape_position(in.place, in.style.x, o.local);
    o.style = in.style;
    o.range = in.range;
    o.rgba = in.rgba;
    o.axis = in.axis;
    o.texels = in.texels;
    return o;
}

@vertex fn field_vertex(in: FieldIn) -> FieldOut { return field_place(in); }

fn field_merged(local: vec2<f32>, first: u32, count: u32, merge: f32) -> vec2<f32> {
    var all = vec2<f32>(field_distance(field_cells[first], local), field_cells[first].fade);
    for (var i = 1u; i < count; i++) {
        let d = field_distance(field_cells[first + i], local);
        let near = max(merge - abs(all.x - d), 0.0) / max(merge, 1e-20);
        let share = 0.5 * near * near;
        let weight = select(1.0 - share, share, all.x < d);
        all = vec2<f32>(min(all.x, d) - share * 0.5 * merge, mix(all.y, field_cells[first + i].fade, weight));
    }
    return all;
}

struct FieldCover { line: vec4<f32>, fill: f32 };

fn field_cover(local: vec2<f32>, style: vec4<f32>, range: vec4<u32>) -> FieldCover {
    let field = field_merged(local, range.x, range.y, style.y);
    let d = field.x * style.x;
    let soft = shape_soft(range.z);
    let whole = shape_coverage(d, soft);
    var edge = 0.0;
    if (style.z > 0.0) {
        edge = (whole - shape_coverage(d + style.z * style.x, soft)) * style.w;
    }
    let line = shape_straight(range.w);
    return FieldCover(line * edge * field.y, (whole - edge * line.a) * field.y);
}

@fragment fn field_fragment(in: FieldOut) -> @location(0) vec4<f32> {
    let cover = field_cover(in.local, in.style, in.range);
    let fill = shape_fill(ShapePaint(in.range.z, in.rgba, in.axis, in.texels), in.local);
    return shape_result(cover.line + fill * cover.fill, in.range.z, in.pos.xy);
}
)";

} // namespace render
