#pragma once

namespace render {

inline constexpr const char* RIBBON_TEXTURE_WGSL = R"(
fn ribbon_rolled(id: u32) -> bool { return (ribbon_shapes[id].paint.x & 32u) != 0u; }

fn ribbon_local(in: RibbonOut, p: vec2<f32>) -> vec2<f32> {
    let id = in.id.x;
    let scale = ribbon_shapes[id].size.x;
    if (!ribbon_rolled(id)) { return p / scale; }
    let way = ribbon_way(in, p);
    let span = ribbon_shapes[id].span;
    let inside = max(min(way.x, span.y * scale - RIBBON_SEAM), span.x * scale);
    let cut = ribbon_cap_kind(ribbon_shapes[id].paint.x) == 0u;
    let at = select(way.x + ribbon_overrun(in, p), inside, cut) + RIBBON_SEAM * 0.5;
    let period = ribbon_shapes[id].axis.z;
    let turn = (at / scale + ribbon_shapes[id].axis.x) / period;
    return vec2<f32>((turn - floor(turn)) * period, way.y * 0.5 / ribbon_edge(id, way.x).half);
}
)";

} // namespace render
