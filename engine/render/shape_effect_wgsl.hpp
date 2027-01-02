#pragma once

namespace render {

inline constexpr const char* SHAPE_EFFECT_WGSL = R"(
@group(2) @binding(0) var shape_aux: texture_2d<f32>;

struct Sprite {
    texel: vec2<f32>,
    cell: vec4<f32>,
    tint: vec4<f32>,
    p0: vec4<f32>,
    p1: vec4<f32>,
    path: vec2<f32>,
};
struct ShapeEffectIn {
    @location(9) box: vec4<f32>,
    @location(10) p0: vec4<f32>,
    @location(11) p1: vec4<f32>,
};

var<private> shape_drawn: ShapePaint;
var<private> shape_box: vec4<f32>;

fn shape_textured() -> bool { return (shape_drawn.flags & 3u) == 3u; }

fn shape_sprite(paint: ShapePaint, box: vec4<f32>, local: vec2<f32>, p0: vec4<f32>, p1: vec4<f32>) -> Sprite {
    shape_drawn = paint;
    shape_box = box;
    let inside = clamp(local, box.xy, box.xy + box.zw);
    if (!shape_textured()) { return Sprite(inside, box, vec4<f32>(1.0), p0, p1, vec2<f32>(0.0)); }
    return Sprite(shape_texel(paint, inside), paint.texels, quad_tint(paint.rgba.x), p0, p1, vec2<f32>(0.0));
}

fn sprite_at(s: Sprite, offset: vec2<f32>) -> vec4<f32> {
    var t = s.texel + offset;
    var local = t;
    var slack = (abs(shape_box.xy) + shape_box.zw) * 2e-6;
    if (shape_textured()) {
        let turn = (t.x - shape_drawn.texels.x) / shape_drawn.texels.z;
        if ((shape_drawn.flags & 32u) != 0u) { t.x -= floor(turn) * shape_drawn.texels.z; }
        let unit = shape_drawn.axis.zw / shape_drawn.texels.zw;
        local = shape_drawn.axis.xy + (t - shape_drawn.texels.xy) * unit;
        slack += unit * 2e-3;
    }
    if (any(local < shape_box.xy - slack) || any(local > shape_box.xy + shape_box.zw + slack)) {
        return vec4<f32>(0.0);
    }
    if (shape_textured()) { return shape_load(shape_drawn.texels, t); }
    return shape_fill(shape_drawn, local);
}

fn sprite_color(s: Sprite) -> vec4<f32> {
    let c = sprite_at(s, vec2<f32>(0.0));
    return vec4<f32>(c.rgb * to_linear(s.tint.rgb), c.a) * s.tint.a;
}

fn aux_at(s: Sprite) -> vec4<f32> {
    let size = vec2<i32>(textureDimensions(shape_aux));
    let t = vec2<i32>(floor(s.texel - s.cell.xy));
    return textureLoad(shape_aux, ((t % size) + size) % size, 0);
}

fn shape_bounded(c: vec4<f32>) -> vec4<f32> {
    let a = clamp(c.a, 0.0, 1.0);
    return vec4<f32>(clamp(c.rgb, vec3<f32>(0.0), vec3<f32>(a)), a);
}
)";

inline constexpr const char* MESH_EFFECT_WGSL = R"(
struct MeshEffectOut {
    @builtin(position) pos: vec4<f32>,
    @location(0) local: vec2<f32>,
    @location(1) edge: vec2<f32>,
    @location(2) @interpolate(flat) flags: u32,
    @location(3) @interpolate(flat) rgba: vec2<u32>,
    @location(4) @interpolate(flat) axis: vec4<f32>,
    @location(5) @interpolate(flat) texels: vec4<f32>,
    @location(6) @interpolate(flat) box: vec4<f32>,
    @location(7) @interpolate(flat) p0: vec4<f32>,
    @location(8) @interpolate(flat) p1: vec4<f32>,
};

@vertex fn mesh_effect_vertex(in: MeshIn, e: ShapeEffectIn) -> MeshEffectOut {
    let o = mesh_place(in);
    return MeshEffectOut(o.pos, o.local, o.edge, o.flags, o.rgba, o.axis, o.texels, e.box, e.p0, e.p1);
}

fn mesh_sprite(in: MeshEffectOut) -> Sprite {
    return shape_sprite(ShapePaint(in.flags, in.rgba, in.axis, in.texels), in.box, in.local, in.p0, in.p1);
}

fn mesh_result(c: vec4<f32>, in: MeshEffectOut) -> vec4<f32> {
    return shape_result(shape_bounded(c) * mesh_share(in.edge, in.flags), in.flags, in.pos.xy);
}
)";

inline constexpr const char* FIELD_EFFECT_WGSL = R"(
struct FieldEffectOut {
    @builtin(position) pos: vec4<f32>,
    @location(0) local: vec2<f32>,
    @location(1) @interpolate(flat) style: vec4<f32>,
    @location(2) @interpolate(flat) range: vec4<u32>,
    @location(3) @interpolate(flat) rgba: vec2<u32>,
    @location(4) @interpolate(flat) axis: vec4<f32>,
    @location(5) @interpolate(flat) texels: vec4<f32>,
    @location(6) @interpolate(flat) box: vec4<f32>,
    @location(7) @interpolate(flat) p0: vec4<f32>,
    @location(8) @interpolate(flat) p1: vec4<f32>,
};

@vertex fn field_effect_vertex(in: FieldIn, e: ShapeEffectIn) -> FieldEffectOut {
    let o = field_place(in);
    return FieldEffectOut(o.pos, o.local, o.style, o.range, o.rgba, o.axis, o.texels, e.box, e.p0, e.p1);
}

fn field_sprite(in: FieldEffectOut) -> Sprite {
    return shape_sprite(ShapePaint(in.range.z, in.rgba, in.axis, in.texels), in.box, in.local, in.p0, in.p1);
}

fn field_result(c: vec4<f32>, in: FieldEffectOut) -> vec4<f32> {
    let cover = field_cover(in.local, in.style, in.range);
    return shape_result(cover.line + shape_bounded(c) * cover.fill, in.range.z, in.pos.xy);
}
)";

inline constexpr const char* RIBBON_EFFECT_WGSL = R"(
fn ribbon_sprite(in: RibbonOut) -> Sprite {
    let id = in.id.x;
    let scale = ribbon_shapes[id].size.x;
    let p = ribbon_point(in);
    let way = ribbon_way(in, p);
    let tint = ribbon_tint(id, way.x);
    let paint = ribbon_fill(id);
    let box = select(ribbon_shapes[id].box, paint.axis, ribbon_rolled(id));
    var s = shape_sprite(paint, box, ribbon_local(in, p), ribbon_shapes[id].p0, ribbon_shapes[id].p1);
    s.tint = vec4<f32>(to_srgb(to_linear(s.tint.rgb) * tint.rgb / max(tint.a, 1e-6)), s.tint.a * tint.a);
    s.path = way / scale + vec2<f32>(ribbon_shapes[id].start, 0.0);
    return s;
}

fn ribbon_result(c: vec4<f32>, in: RibbonOut) -> vec4<f32> {
    let cover = ribbon_spot(in, ribbon_point(in)).cover;
    return shape_result(shape_bounded(c) * cover, ribbon_grain(in.id.x), in.pos.xy);
}

fn ribbon_once_result(c: vec4<f32>, in: RibbonOut) -> vec4<f32> {
    let spot = ribbon_spot(in, ribbon_point(in));
    let paint = shape_bounded(c) * spot.cover;
    if (ribbon_waits(in, spot, paint.a)) { discard; }
    return shape_result(paint, ribbon_grain(in.id.x), in.pos.xy);
}
)";

} // namespace render
