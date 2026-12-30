#pragma once

namespace render {

inline constexpr const char* MESH_WGSL = R"(
struct MeshIn {
    @location(0) at: vec2<f32>,
    @location(1) edge: vec2<f32>,
    @location(2) out: vec2<i32>,
    @location(3) place: vec4<f32>,
    @location(4) axis: vec4<f32>,
    @location(5) texels: vec4<f32>,
    @location(6) rgba: vec2<u32>,
    @location(7) scale: f32,
    @location(8) flags: u32,
};
struct MeshOut {
    @builtin(position) pos: vec4<f32>,
    @location(0) local: vec2<f32>,
    @location(1) edge: vec2<f32>,
    @location(2) @interpolate(flat) flags: u32,
    @location(3) @interpolate(flat) rgba: vec2<u32>,
    @location(4) @interpolate(flat) axis: vec4<f32>,
    @location(5) @interpolate(flat) texels: vec4<f32>,
};

@vertex fn mesh_vertex(in: MeshIn) -> MeshOut {
    var o: MeshOut;
    let thick = in.edge.y * in.scale;
    let reach = 0.5 + max(0.5 - thick, 0.0);
    let outer = any(in.out != vec2<i32>(0, 0));
    o.local = in.at + vec2<f32>(in.out) / 4096.0 * (reach / in.scale);
    o.edge = vec2<f32>(select(-in.edge.x * in.scale, reach, outer), thick);
    o.pos = shape_position(in.place, in.scale, o.local);
    o.flags = in.flags;
    o.rgba = in.rgba;
    o.axis = in.axis;
    o.texels = in.texels;
    return o;
}

@fragment fn mesh_fragment(in: MeshOut) -> @location(0) vec4<f32> {
    let raise = max(0.5 - in.edge.y, 0.0);
    let share = coverage(in.edge.x - raise, shape_soft(in.flags)) * min(2.0 * in.edge.y, 1.0);
    let c = fill_paint(Paint(in.flags, in.rgba, in.axis, in.texels), in.local) * share;
    return shape_result(c, in.flags, in.pos.xy);
}
)";

} // namespace render
