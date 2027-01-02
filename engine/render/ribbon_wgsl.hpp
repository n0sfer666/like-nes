#pragma once

namespace render {

inline constexpr const char* RIBBON_SHAPE_WGSL = R"(
struct RibbonShape {
    place: vec4<f32>,
    size: vec4<f32>,
    span: vec4<f32>,
    axis: vec4<f32>,
    texels: vec4<f32>,
    stop_at: vec4<f32>,
    stop_width: vec4<f32>,
    stop_rgba: vec4<u32>,
    paint: vec4<u32>,
    count: u32,
    reach: f32,
    fade: f32,
    start: f32,
    box: vec4<f32>,
    p0: vec4<f32>,
    p1: vec4<f32>,
    dash: vec4<f32>,
};
@group(1) @binding(2) var<storage, read> ribbon_shapes: array<RibbonShape>;

struct RibbonPiece {
    at: vec2<f32>,
    dir: vec2<f32>,
    after: vec2<f32>,
    ends: vec2<f32>,
    along: f32,
    length: f32,
    inner: f32,
};

const RIBBON_FAR: f32 = 1e30;
const RIBBON_SEAM: f32 = 0.0078125;
const RIBBON_BEND: f32 = 0.5775;

fn ribbon_join_kind(flags: u32) -> u32 { return (flags >> 8u) & 3u; }
fn ribbon_cap_kind(flags: u32) -> u32 { return (flags >> 12u) & 3u; }
fn ribbon_side(dir: vec2<f32>) -> vec2<f32> { return vec2<f32>(-dir.y, dir.x); }
fn ribbon_half_turn(dir: vec2<f32>, after: vec2<f32>) -> f32 {
    return sqrt(max((1.0 + dot(dir, after)) * 0.5, 0.0));
}
fn ribbon_mitered(id: u32, half_turn: f32) -> bool {
    return ribbon_join_kind(ribbon_shapes[id].paint.x) == 0u && half_turn * ribbon_shapes[id].size.z >= 1.0;
}
)";

inline constexpr const char* RIBBON_OUT_WGSL = R"(
struct RibbonOut {
    @builtin(position) pos: vec4<f32>,
    @location(0) screen: vec2<f32>,
    @location(1) @interpolate(flat) at_a: vec4<f32>,
    @location(2) @interpolate(flat) at_b: vec4<f32>,
    @location(3) @interpolate(flat) dir_a: vec4<f32>,
    @location(4) @interpolate(flat) dir_b: vec4<f32>,
    @location(5) @interpolate(flat) prev: vec4<f32>,
    @location(6) @interpolate(flat) own: vec4<f32>,
    @location(7) @interpolate(flat) next: vec4<f32>,
    @location(8) @interpolate(flat) inner: vec3<f32>,
    @location(9) @interpolate(flat) id: vec2<u32>,
};

fn ribbon_phase(vi: u32) -> u32 { return (vi / 6u) << 2u; }
)";

inline constexpr const char* RIBBON_PLACE_WGSL = R"(
fn ribbon_ends(id: u32, start: f32, end: f32) -> vec3<f32> {
    let scale = ribbon_shapes[id].size.x;
    let span = ribbon_shapes[id].span;
    let shown = span.x < end && span.y > start;
    let head = select(-1.0, (span.x - start) * scale, span.x >= start);
    let tail = select(-1.0, (span.y - start) * scale, span.y <= end);
    return vec3<f32>(head, tail, select(-1.0, (end - start) * scale, shown));
}

fn ribbon_turn(dir: vec2<f32>, after: vec2<f32>) -> f32 {
    return dot(ribbon_side(dir), after) / max(1.0 + dot(dir, after), 1e-6);
}

fn ribbon_inner(turns: vec4<f32>, long: vec3<f32>) -> f32 {
    let side = sign(turns.y);
    let bends = turns * side;
    if (min(bends.y, bends.z) <= 0.0 || any(bends < vec4<f32>(0.0)) || any(bends > vec4<f32>(RIBBON_BEND))) {
        return 0.0;
    }
    let t = bends.yz;
    let even = long.y / (t.x + t.y);
    let before = even * t.x <= long.x;
    let behind = even * t.y <= long.z;
    if (before && behind) { return side * even; }
    if (!before && long.y - long.x <= long.z) { return side * (long.y - long.x) / t.y; }
    if (!behind && long.y - long.z <= long.x) { return side * (long.y - long.z) / t.x; }
    return 0.0;
}

fn ribbon_overhang(id: u32, reach: f32, dir: vec2<f32>, after: vec2<f32>) -> f32 {
    let wedge = select(1.0, abs(dot(ribbon_side(dir), after)), dot(dir, after) > 0.0);
    let mitered = ribbon_mitered(id, ribbon_half_turn(dir, after));
    return reach * select(wedge, max(wedge, abs(ribbon_turn(dir, after))), mitered);
}

fn ribbon_corner(id: u32, corner: vec2<f32>, dir: vec2<f32>, after: vec2<f32>, ends: vec3<f32>) -> vec2<f32> {
    let reach = max(ribbon_shapes[id].reach, 0.5) + 1.0;
    let cap = select(reach, 1.0, ribbon_cap_kind(ribbon_shapes[id].paint.x) == 0u);
    let slack = 0.125;
    let first = select(-slack, ends.x - cap, ends.x >= 0.0);
    let last = select(ends.z + ribbon_overhang(id, reach, dir, after) + slack, ends.y + cap, ends.y >= 0.0);
    return dir * mix(first, last, corner.x) + ribbon_side(dir) * mix(-reach, reach, corner.y);
}
)";

inline constexpr const char* RIBBON_VERTEX_WGSL = R"(
struct RibbonPoint { at: vec2<f32>, along: f32, ribbon: u32 };
@group(1) @binding(1) var<storage, read> ribbon_points: array<RibbonPoint>;

@vertex fn ribbon_vertex(@builtin(vertex_index) vi: u32, @builtin(instance_index) ii: u32) -> RibbonOut {
    let id = ribbon_points[ii].ribbon;
    let first = ribbon_shapes[id].paint.w;
    let count = i32(ribbon_shapes[id].count);
    let closed = (ribbon_shapes[id].paint.x & 8u) != 0u;
    let place = ribbon_shapes[id].place;
    let scale = ribbon_shapes[id].size.x;
    let own = i32(ii - first);
    var raw: array<vec2<f32>, 8>;
    var at: array<vec2<f32>, 8>;
    var along: array<f32, 8>;
    for (var i = 0; i < 8; i++) {
        let k = own + i - 3;
        let point = ribbon_points[first + u32(select(clamp(k, 0, count - 1), (k + 2 * count) % count, closed))];
        raw[i] = point.at;
        at[i] = point.at * scale;
        along[i] = point.along;
    }
    var dir: array<vec2<f32>, 7>;
    var long: array<f32, 7>;
    var ends: array<vec3<f32>, 7>;
    for (var i = 0; i < 7; i++) {
        let k = own + i - 3;
        let arm = raw[i + 1] - raw[i];
        long[i] = length(arm) * scale;
        dir[i] = arm / max(length(arm), 1e-30);
        let real = closed || (k >= 0 && k < count - 1);
        let end = select(along[i + 1], ribbon_shapes[id].size.w, closed && (k + 2 * count) % count == count - 1);
        ends[i] = select(vec3<f32>(-1.0), ribbon_ends(id, along[i], end), real);
    }
    var turn: array<f32, 6>;
    for (var i = 0; i < 6; i++) { turn[i] = ribbon_turn(dir[i], dir[i + 1]); }
    var out: RibbonOut;
    out.at_a = vec4<f32>(at[2], at[3]);
    out.at_b = vec4<f32>(at[4], dir[5]);
    out.dir_a = vec4<f32>(dir[2], dir[3]);
    out.dir_b = vec4<f32>(dir[4], 0.0, 0.0);
    out.prev = vec4<f32>(ends[2], along[2] * scale);
    out.own = vec4<f32>(ends[3], along[3] * scale);
    out.next = vec4<f32>(ends[4], along[4] * scale);
    out.inner = vec3<f32>(
        ribbon_inner(vec4<f32>(turn[0], turn[1], turn[2], turn[3]), vec3<f32>(long[1], long[2], long[3])),
        ribbon_inner(vec4<f32>(turn[1], turn[2], turn[3], turn[4]), vec3<f32>(long[2], long[3], long[4])),
        ribbon_inner(vec4<f32>(turn[2], turn[3], turn[4], turn[5]), vec3<f32>(long[3], long[4], long[5])));
    out.id = vec2<u32>(id, select(0u, 1u, own == 0) | select(0u, 2u, own == count - 1) | ribbon_phase(vi));
    if (ends[3].z < 0.0) { return out; }
    let corner = at[3] + ribbon_corner(id, quad_corner(vi % 6u), dir[3], dir[4], ends[3]);
    out.screen = round((place.xy + place.zw * corner.x + ribbon_side(place.zw) * corner.y) * 16.0) / 16.0;
    out.pos = shape_position(vec4<f32>(out.screen, 1.0, 0.0), 1.0, vec2<f32>(0.0, 0.0));
    return out;
}
)";

} // namespace render
