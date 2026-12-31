#include "quad_pipeline.hpp"

#include <array>
#include <string>

#include "gpu_util.hpp"
#include "quad_batch.hpp"
#include "quad_trim_wgsl.hpp"
#include "quad_wgsl.hpp"

namespace render {
namespace {

// Флип — порядок Tiled (D, затем H, затем V) в обратную сторону: от угла выхода к углу
// источника. Тексель считается от центра пикселя, а не интерполяцией: на границе двух текселей
// округление интерполяции своё у каждого треугольника, и лента обрезки расходилась бы с квадом.
const char* kWgsl = R"(
struct Screen { size: vec2<f32>, pad: vec2<f32> };
@group(0) @binding(0) var<uniform> screen: Screen;
@group(0) @binding(1) var tex: texture_2d<f32>;

struct VIn {
    @builtin(vertex_index) vi: u32,
    @location(0) rect: vec4<f32>,
    @location(1) src: vec4<f32>,
    @location(2) rgba: u32,
    @location(3) flip: u32,
    @location(4) dir: vec2<f32>,
};
struct VOut {
    @builtin(position) pos: vec4<f32>,
    @location(0) texel: vec2<f32>,
    @location(1) @interpolate(flat) src: vec4<f32>,
    @location(2) @interpolate(flat) tint: vec4<f32>,
    @location(3) @interpolate(flat) axes: vec4<f32>,
    @location(4) @interpolate(flat) middle: vec4<f32>,
};

@vertex fn vs(in: VIn) -> VOut {
    let c = place_corner(in.vi, in.src, in.flip);
    var o: VOut;
    o.pos = quad_position(in.rect, in.dir, c, screen.size);
    o.texel = quad_texel(in.src, in.flip, c);
    o.src = in.src;
    o.tint = quad_tint(in.rgba);
    let map = quad_map(in.rect, in.src, in.flip, in.dir);
    o.axes = map.axes;
    o.middle = map.middle;
    return o;
}

fn sample_quad(in: VOut) -> vec4<f32> {
    let texel = quad_pixel_texel(in.pos.xy, in.axes, in.middle, in.texel);
    return textureLoad(tex, vec2<i32>(quad_cell_texel(in.src, texel)), 0);
}

@fragment fn fs_srgb(in: VOut) -> @location(0) vec4<f32> {
    let c = sample_quad(in);
    return vec4<f32>(c.rgb * to_linear(in.tint.rgb), c.a) * in.tint.a;
}

@fragment fn fs_unorm(in: VOut) -> @location(0) vec4<f32> {
    let c = sample_quad(in);
    var straight = c.rgb;
    if (c.a == 0.0) {
        straight = vec3<f32>(0.0);
    } else if (c.a < 1.0) {
        straight = to_srgb(min(to_linear(c.rgb) / c.a, vec3<f32>(1.0)));
    }
    let a = c.a * in.tint.a;
    return vec4<f32>(straight * in.tint.rgb * a, a);
}
)";

} // namespace

bool quad_target_srgb(WGPUTextureFormat target) {
    return srgb_format(target);
}

WGPURenderPipeline make_quad_pipeline(WGPUDevice device, const PassFormat& target,
                                      WGPUBindGroupLayout layout, WGPUBindGroupLayout trims) {
    WGPUPipelineLayoutDescriptor pld = {};
    const WGPUBindGroupLayout groups[2] = {layout, trims};
    pld.bindGroupLayoutCount = trims != nullptr ? 2 : 1; pld.bindGroupLayouts = groups;
    WGPUPipelineLayout pl = wgpuDeviceCreatePipelineLayout(device, &pld);
    const char* corner = trims != nullptr ? QUAD_TRIM_WGSL : QUAD_WHOLE_WGSL;
    WGPUShaderModule sm =
        make_shader(device, (std::string(QUAD_PLACE_WGSL) + QUAD_SOURCE_WGSL + corner + kWgsl).c_str());

    const std::array<WGPUVertexAttribute, 5> attributes = quad_attributes();
    WGPUVertexBufferLayout vbl = {};
    vbl.arrayStride = sizeof(Quad); vbl.stepMode = WGPUVertexStepMode_Instance;
    vbl.attributeCount = attributes.size(); vbl.attributes = attributes.data();

    WGPUBlendState blend = {};
    blend.color.operation = WGPUBlendOperation_Add;
    blend.color.srcFactor = WGPUBlendFactor_One;
    blend.color.dstFactor = WGPUBlendFactor_OneMinusSrcAlpha;
    blend.alpha.operation = WGPUBlendOperation_Add;
    blend.alpha.srcFactor = WGPUBlendFactor_One;
    blend.alpha.dstFactor = WGPUBlendFactor_OneMinusSrcAlpha;
    WGPUColorTargetState ct = {};
    ct.format = target.color; ct.blend = &blend; ct.writeMask = WGPUColorWriteMask_All;
    WGPUFragmentState fs = {};
    fs.module = sm; fs.entryPoint = quad_target_srgb(target.color) ? "fs_srgb" : "fs_unorm";
    fs.targetCount = 1; fs.targets = &ct;

    const WGPUDepthStencilState depth = depth_state(target, DepthUse::Test);
    WGPURenderPipelineDescriptor rp = {};
    rp.layout = pl;
    rp.vertex.module = sm; rp.vertex.entryPoint = "vs";
    rp.vertex.bufferCount = 1; rp.vertex.buffers = &vbl;
    rp.primitive.topology = WGPUPrimitiveTopology_TriangleList;
    rp.primitive.cullMode = WGPUCullMode_None;
    rp.multisample.count = 1; rp.multisample.mask = 0xFFFFFFFF;
    rp.fragment = &fs;
    rp.depthStencil = target.deep() ? &depth : nullptr;
    WGPURenderPipeline pipe = wgpuDeviceCreateRenderPipeline(device, &rp);

    wgpuShaderModuleRelease(sm);
    wgpuPipelineLayoutRelease(pl);
    return pipe;
}

WGPUTextureFormat quad_texel_format(WGPUTextureFormat target) {
    return quad_target_srgb(target) ? WGPUTextureFormat_RGBA8UnormSrgb : WGPUTextureFormat_RGBA8Unorm;
}

} // namespace render
