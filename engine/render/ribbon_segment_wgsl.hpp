#pragma once

namespace render {

inline constexpr const char* RIBBON_SEGMENT_WGSL = R"(
struct RibbonSegment {
    @location(0) top: vec4<f32>,
    @location(1) bottom: vec4<f32>,
    @location(2) at_a: vec4<f32>,
    @location(3) at_b: vec4<f32>,
    @location(4) dir_a: vec4<f32>,
    @location(5) dir_b: vec2<f32>,
    @location(6) prev: vec4<f32>,
    @location(7) own: vec4<f32>,
    @location(8) next: vec4<f32>,
    @location(9) inner: vec3<f32>,
    @location(10) id: vec2<u32>,
};

@vertex fn ribbon_segment_vertex(@builtin(vertex_index) vi: u32, segment: RibbonSegment) -> RibbonOut {
    let corner = quad_corner(vi % 6u);
    let row = select(segment.top, segment.bottom, corner.y > 0.5);
    var out: RibbonOut;
    out.screen = select(row.xy, row.zw, corner.x > 0.5);
    out.pos = shape_position(vec4<f32>(out.screen, 1.0, 0.0), 1.0, vec2<f32>(0.0, 0.0));
    out.at_a = segment.at_a;
    out.at_b = segment.at_b;
    out.dir_a = segment.dir_a;
    out.dir_b = vec4<f32>(segment.dir_b, 0.0, 0.0);
    out.prev = segment.prev;
    out.own = segment.own;
    out.next = segment.next;
    out.inner = segment.inner;
    out.id = vec2<u32>(segment.id.x, segment.id.y | ribbon_phase(vi));
    return out;
}
)";

} // namespace render
