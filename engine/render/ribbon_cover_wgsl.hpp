#pragma once

namespace render {

inline constexpr const char* RIBBON_COVER_WGSL = R"(
struct RibbonStep { stop: u32, part: f32, gap: f32 };
struct RibbonEdge { half: f32, slope: f32, fade: f32 };

fn ribbon_step(id: u32, along: f32) -> RibbonStep {
    let span = ribbon_shapes[id].span;
    let t = clamp((along - span.z) * span.w, 0.0, 1.0);
    let at = ribbon_shapes[id].stop_at;
    var stop = 0u;
    for (var i = 1u; i < 4u; i++) { if (t >= at[i]) { stop = i; } }
    if (stop == 3u || t <= at[stop]) { return RibbonStep(stop, 0.0, 1.0); }
    let gap = at[stop + 1u] - at[stop];
    return RibbonStep(stop, (t - at[stop]) / gap, gap);
}

fn ribbon_edge(id: u32, along: f32) -> RibbonEdge {
    let step = ribbon_step(id, along);
    let widths = ribbon_shapes[id].stop_width;
    let base = widths[step.stop];
    let rise = widths[min(step.stop + 1u, 3u)] - base;
    let half = ribbon_shapes[id].size.y;
    let raw = half * (base + rise * step.part);
    if (raw <= 0.5) { return RibbonEdge(0.5, 0.0, raw * 2.0); }
    let slope = select(0.0, half * rise / step.gap * ribbon_shapes[id].span.w, step.part > 0.0);
    return RibbonEdge(raw, slope, 1.0);
}

fn ribbon_tint(id: u32, along: f32) -> vec4<f32> {
    let step = ribbon_step(id, along);
    let rgba = ribbon_shapes[id].stop_rgba;
    return mix(shape_straight(rgba[step.stop]), shape_straight(rgba[min(step.stop + 1u, 3u)]), step.part);
}

fn ribbon_join(id: u32, g: RibbonPiece, q: vec2<f32>) -> vec2<f32> {
    if (dot(q, g.after) >= -0.5 * RIBBON_SEAM) { return vec2<f32>(RIBBON_FAR, 0.0); }
    let along = g.along + g.length;
    let half = ribbon_edge(id, along).half;
    let half_turn = ribbon_half_turn(g.dir, g.after);
    if (ribbon_join_kind(ribbon_shapes[id].paint.x) == 2u) { return vec2<f32>(length(q) - half, along); }
    let away = max(abs(dot(q, ribbon_side(g.dir))), abs(dot(q, ribbon_side(g.after)))) - half;
    if (ribbon_mitered(id, half_turn)) { return vec2<f32>(away, along); }
    let tip = g.dir - g.after;
    return vec2<f32>(max(away, dot(q, tip) / max(length(tip), 1e-6) - half * half_turn), along);
}

fn ribbon_cap(kind: u32, past: f32, away: f32, half: f32) -> f32 {
    switch (kind) {
        case 1u: { return past - half; }
        case 2u: { return select(-RIBBON_FAR, length(vec2<f32>(past, away)) - half, past > 0.0); }
        default: { return past; }
    }
}

fn ribbon_distance(id: u32, g: RibbonPiece, p: vec2<f32>) -> vec2<f32> {
    if (g.length < 0.0) { return vec2<f32>(RIBBON_FAR, 0.0); }
    let head = g.ends.x >= 0.0;
    let tail = g.ends.y >= 0.0;
    let first = max(g.ends.x, 0.0);
    let last = select(g.length, g.ends.y, tail);
    let q = p - g.at;
    let s = dot(q, g.dir);
    let away = dot(q, ribbon_side(g.dir));
    if (s < first - RIBBON_SEAM && !head) { return vec2<f32>(RIBBON_FAR, 0.0); }
    if (s > last + RIBBON_SEAM && !tail) { return ribbon_join(id, g, q - g.dir * g.length); }
    if (away * sign(g.inner) > abs(g.inner) + RIBBON_SEAM) { return vec2<f32>(RIBBON_FAR, 0.0); }
    let along = g.along + clamp(s, first, last);
    let edge = ribbon_edge(id, along);
    let cap = ribbon_cap_kind(ribbon_shapes[id].paint.x);
    var d = (abs(away) - edge.half) / sqrt(1.0 + edge.slope * edge.slope);
    if (head) { d = max(d, ribbon_cap(cap, first - s, away, edge.half)); }
    if (tail) { d = max(d, ribbon_cap(cap, s - last, away, edge.half)); }
    return vec2<f32>(d, along);
}
)";

inline constexpr const char* RIBBON_SPOT_WGSL = R"(
const RIBBON_WHOLE: f32 = 0.996;

struct RibbonSpot { along: f32, cover: f32, part: f32 };

fn ribbon_point(in: RibbonOut) -> vec2<f32> {
    let place = ribbon_shapes[in.id.x].place;
    let arm = round(in.screen * 256.0) / 256.0 - place.xy;
    return vec2<f32>(dot(arm, place.zw), dot(arm, ribbon_side(place.zw)));
}

fn ribbon_spot(in: RibbonOut, p: vec2<f32>) -> RibbonSpot {
    let id = in.id.x;
    let own = ribbon_distance(id, RibbonPiece(in.at_a.zw, in.dir_a.zw, in.dir_b.xy, in.own.xy, in.own.w, in.own.z,
        in.inner.y), p);
    if (own.x >= 0.5) { return RibbonSpot(own.y, 0.0, 0.0); }
    let prev = ribbon_distance(id, RibbonPiece(in.at_a.xy, in.dir_a.xy, in.dir_a.zw, in.prev.xy, in.prev.w, in.prev.z,
        in.inner.x), p);
    let next = ribbon_distance(id, RibbonPiece(in.at_b.xy, in.dir_b.xy, in.at_b.zw, in.next.xy, in.next.w, in.next.z,
        in.inner.z), p);
    let before = select(prev.x <= own.x, prev.x < own.x, (in.id.y & 1u) != 0u);
    let behind = select(next.x < own.x, next.x <= own.x, (in.id.y & 2u) != 0u);
    if (before || behind) { return RibbonSpot(own.y, 0.0, 0.0); }
    let soft = shape_soft(ribbon_shapes[id].paint.x);
    let part = ribbon_dashed(in, p, shape_coverage(own.x, soft));
    let fade = ribbon_dash_level(id) * ribbon_edge(id, own.y).fade * ribbon_shapes[id].fade;
    return RibbonSpot(own.y, part * fade, part);
}

fn ribbon_fill(id: u32) -> ShapePaint {
    let paint = ribbon_shapes[id].paint;
    var axis = ribbon_shapes[id].axis;
    if (ribbon_rolled(id)) { axis.x = 0.0; }
    return ShapePaint(paint.x, paint.yz, axis, ribbon_shapes[id].texels);
}

fn ribbon_grain(id: u32) -> u32 {
    let flags = ribbon_shapes[id].paint.x;
    return select(flags, 2u, (flags & 16u) != 0u);
}

fn ribbon_waits(in: RibbonOut, spot: RibbonSpot, alpha: f32) -> bool {
    return min(spot.cover, alpha) <= 0.0 || ((in.id.y >> 2u) == 1u && spot.part < RIBBON_WHOLE);
}
)";

inline constexpr const char* RIBBON_FRAGMENT_WGSL = R"(
fn ribbon_paint(in: RibbonOut, p: vec2<f32>, spot: RibbonSpot) -> vec4<f32> {
    let id = in.id.x;
    return shape_fill(ribbon_fill(id), ribbon_local(in, p)) * ribbon_tint(id, spot.along) * spot.cover;
}

@fragment fn ribbon_fragment(in: RibbonOut) -> @location(0) vec4<f32> {
    let p = ribbon_point(in);
    let spot = ribbon_spot(in, p);
    if (spot.cover <= 0.0) { return vec4<f32>(0.0); }
    return shape_result(ribbon_paint(in, p, spot), ribbon_grain(in.id.x), in.pos.xy);
}

@fragment fn ribbon_once_fragment(in: RibbonOut) -> @location(0) vec4<f32> {
    let p = ribbon_point(in);
    let spot = ribbon_spot(in, p);
    if (ribbon_waits(in, spot, 1.0)) { discard; }
    let paint = ribbon_paint(in, p, spot);
    if (ribbon_waits(in, spot, paint.a)) { discard; }
    return shape_result(paint, ribbon_grain(in.id.x), in.pos.xy);
}

@fragment fn ribbon_erase_fragment(in: RibbonOut) -> @location(0) vec4<f32> { return vec4<f32>(0.0); }
)";

} // namespace render
