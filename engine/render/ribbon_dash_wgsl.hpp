#pragma once

namespace render {

inline constexpr const char* RIBBON_WAY_WGSL = R"(
fn ribbon_bend(rounded: bool, q: vec2<f32>, dir: vec2<f32>, after: vec2<f32>) -> f32 {
    let side = ribbon_side(dir);
    let away = select(max(abs(dot(q, side)), abs(dot(q, ribbon_side(after)))), length(q), rounded);
    return select(away, -away, dot(side, after) > 0.0);
}

fn ribbon_way(in: RibbonOut, p: vec2<f32>) -> vec2<f32> {
    let dir = in.dir_a.zw;
    let q = p - in.at_a.zw;
    let s = dot(q, dir);
    let tail = in.own.y >= 0.0;
    let along = in.own.w + clamp(s, max(in.own.x, 0.0), select(in.own.z, in.own.y, tail));
    if (tail || s <= in.own.z + RIBBON_SEAM) { return vec2<f32>(along, dot(q, ribbon_side(dir))); }
    let rounded = ribbon_join_kind(ribbon_shapes[in.id.x].paint.x) == 2u;
    return vec2<f32>(along, ribbon_bend(rounded, q - dir * in.own.z, dir, in.dir_b.xy));
}
)";

inline constexpr const char* RIBBON_DASH_WGSL = R"(
fn ribbon_overrun(in: RibbonOut, p: vec2<f32>) -> f32 {
    let s = dot(p - in.at_a.zw, in.dir_a.zw);
    return select(0.0, min(s - in.own.x, 0.0), in.own.x >= 0.0) + select(0.0, max(s - in.own.y, 0.0), in.own.y >= 0.0);
}

fn ribbon_dash(id: u32, turn: f32, at: f32, away: f32) -> f32 {
    let dash = ribbon_shapes[id].dash;
    let scale = ribbon_shapes[id].size.x;
    let span = ribbon_shapes[id].span;
    let first = turn * dash.y - dash.z;
    let last = first + dash.x;
    let slack = select(-RIBBON_SEAM, RIBBON_SEAM, dash.x == 0.0) / scale;
    if (first > span.y + slack || last < span.x - slack) { return 0.0; }
    let kind = ribbon_cap_kind(ribbon_shapes[id].paint.x);
    let soft = shape_soft(ribbon_shapes[id].paint.x);
    let cut = soft && kind == 0u;
    let before = (select(first, max(first, span.x), cut) - at) * scale;
    let behind = (at - select(last, min(last, span.y), cut)) * scale;
    let past = max(before, behind);
    var half = 0.0;
    if (kind != 0u) { half = ribbon_edge(id, select(first, last, behind > before) * scale).half; }
    if (kind == 2u) { return shape_coverage(ribbon_cap(kind, past, away, half), soft); }
    if (!soft) { return select(0.0, 1.0, past < half); }
    return clamp(min(0.5, half - before) + min(0.5, half - behind), 0.0, 1.0);
}

fn ribbon_dashed(in: RibbonOut, p: vec2<f32>, cover: f32) -> f32 {
    let id = in.id.x;
    let dash = ribbon_shapes[id].dash;
    if (dash.y <= 0.0 || cover <= 0.0) { return cover; }
    let way = ribbon_way(in, p);
    let span = ribbon_shapes[id].span;
    let at = (way.x + ribbon_overrun(in, p)) / ribbon_shapes[id].size.x;
    let turn = floor((clamp(at, span.x, span.y) + dash.z - dash.x * 0.5) / dash.y);
    let near = ribbon_dash(id, turn, at, way.y);
    let next = ribbon_dash(id, turn + 1.0, at, way.y);
    let rounded = ribbon_cap_kind(ribbon_shapes[id].paint.x) == 2u;
    let drawn = select(min(near + next, 1.0), max(near, next), rounded);
    return min(cover, drawn / max(dash.w, 1e-6));
}

fn ribbon_dash_level(id: u32) -> f32 {
    let dash = ribbon_shapes[id].dash;
    return select(1.0, dash.w, dash.y > 0.0);
}
)";

} // namespace render
