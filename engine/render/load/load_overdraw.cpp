#include "load_overdraw.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <string>
#include <utility>

#include "gpu_util.hpp"
#include "load_gpu.hpp"
#include "quad_wgsl.hpp"
#include "render_capture.hpp"

namespace renderload {
namespace {

constexpr WGPUTextureFormat COUNT_FORMAT = WGPUTextureFormat_RGBA8Unorm;
constexpr uint32_t STEPS_PER_COLOR = 4;
using Color = std::array<uint8_t, 3>;
constexpr std::array<Color, 7> RAMP = {{{0, 0, 0}, {0, 0, 200}, {0, 170, 170}, {0, 190, 0},
                                        {230, 220, 0}, {230, 0, 0}, {255, 255, 255}}};

const char* const kCountWgsl = R"(
@group(0) @binding(0) var<uniform> screen: vec4<f32>;

@vertex fn vs(@builtin(vertex_index) vi: u32,
              @location(0) rect: vec4<f32>,
              @location(1) dir: vec2<f32>) -> @builtin(position) vec4<f32> {
    return quad_position(rect, dir, quad_corner(vi), screen.xy);
}

@fragment fn fs() -> @location(0) vec4<f32> {
    return vec4<f32>(1.0 / 255.0);
}
)";

Layout make_layout(WGPUDevice device) {
    WGPUBindGroupLayoutEntry e = {};
    e.visibility = WGPUShaderStage_Vertex;
    e.buffer.type = WGPUBufferBindingType_Uniform;
    e.buffer.minBindingSize = 16;
    WGPUBindGroupLayoutDescriptor d = {};
    d.entryCount = 1;
    d.entries = &e;
    return Layout(wgpuDeviceCreateBindGroupLayout(device, &d));
}

Pipeline make_pipeline(WGPUDevice device, WGPUBindGroupLayout layout) {
    WGPUPipelineLayoutDescriptor pld = {};
    pld.bindGroupLayoutCount = 1;
    pld.bindGroupLayouts = &layout;
    const Own<WGPUPipelineLayoutImpl> pl(wgpuDeviceCreatePipelineLayout(device, &pld));
    const Own<WGPUShaderModuleImpl> shader(
        make_shader(device, (std::string(render::QUAD_PLACE_WGSL) + kCountWgsl).c_str()));

    std::array<WGPUVertexAttribute, 2> place = {};
    place[0].format = WGPUVertexFormat_Float32x4;
    place[0].offset = offsetof(render::Quad, x);
    place[1].format = WGPUVertexFormat_Float32x2;
    place[1].offset = offsetof(render::Quad, dx);
    place[1].shaderLocation = 1;
    WGPUVertexBufferLayout vbl = {};
    vbl.arrayStride = sizeof(render::Quad);
    vbl.stepMode = WGPUVertexStepMode_Instance;
    vbl.attributeCount = place.size();
    vbl.attributes = place.data();

    WGPUBlendState blend = {};
    blend.color.operation = blend.alpha.operation = WGPUBlendOperation_Add;
    blend.color.srcFactor = blend.alpha.srcFactor = WGPUBlendFactor_One;
    blend.color.dstFactor = blend.alpha.dstFactor = WGPUBlendFactor_One;
    WGPUColorTargetState target = {};
    target.format = COUNT_FORMAT;
    target.blend = &blend;
    target.writeMask = WGPUColorWriteMask_All;
    WGPUFragmentState fs = {};
    fs.module = shader.get();
    fs.entryPoint = "fs";
    fs.targetCount = 1;
    fs.targets = &target;

    WGPURenderPipelineDescriptor rp = {};
    rp.layout = pl.get();
    rp.vertex.module = shader.get();
    rp.vertex.entryPoint = "vs";
    rp.vertex.bufferCount = 1;
    rp.vertex.buffers = &vbl;
    rp.primitive.topology = WGPUPrimitiveTopology_TriangleList;
    rp.primitive.cullMode = WGPUCullMode_None;
    rp.multisample.count = 1;
    rp.multisample.mask = 0xFFFFFFFF;
    rp.fragment = &fs;
    return Pipeline(wgpuDeviceCreateRenderPipeline(device, &rp));
}

} // namespace

Overdraw summarize_overdraw(std::vector<uint8_t> counts) {
    Overdraw out;
    uint64_t sum = 0;
    for (const uint8_t c : counts) {
        sum += c;
        out.peak = std::max<uint32_t>(out.peak, c);
    }
    if (!counts.empty()) out.mean = static_cast<double>(sum) / static_cast<double>(counts.size());
    out.saturated = out.peak == 255;
    out.counts = std::move(counts);
    return out;
}

std::optional<Overdraw> count_overdraw(const GpuContext& gpu, std::span<const render::Quad> quads,
                                       uint32_t w, uint32_t h) {
    if (quads.empty() || w == 0 || h == 0) return std::nullopt;
    const Target target = make_target(gpu.device, w, h, COUNT_FORMAT);
    const Layout layout = make_layout(gpu.device);
    const Pipeline pipeline = make_pipeline(gpu.device, layout.get());
    const float screen[4] = {static_cast<float>(w), static_cast<float>(h), 0, 0};
    const Buffer uniform = make_filled_buffer(gpu, WGPUBufferUsage_Uniform, screen, sizeof(screen));
    const Buffer rects =
        make_filled_buffer(gpu, WGPUBufferUsage_Vertex, quads.data(), quads.size_bytes());
    if (!target || !layout || !pipeline || !uniform || !rects) return std::nullopt;

    WGPUBindGroupEntry e = {};
    e.buffer = uniform.get();
    e.size = sizeof(screen);
    WGPUBindGroupDescriptor gd = {};
    gd.layout = layout.get();
    gd.entryCount = 1;
    gd.entries = &e;
    const Group group(wgpuDeviceCreateBindGroup(gpu.device, &gd));
    if (!group) return std::nullopt;

    submit(gpu, [&](WGPUCommandEncoder enc) {
        render_pass(enc, target.view.get(), nullptr, [&](WGPURenderPassEncoder pass) {
            wgpuRenderPassEncoderSetPipeline(pass, pipeline.get());
            wgpuRenderPassEncoderSetBindGroup(pass, 0, group.get(), 0, nullptr);
            wgpuRenderPassEncoderSetVertexBuffer(pass, 0, rects.get(), 0, quads.size_bytes());
            wgpuRenderPassEncoderDraw(pass, 6, static_cast<uint32_t>(quads.size()), 0, 0);
        });
    });
    const std::vector<uint8_t> px =
        capture::readback_rgba(gpu.device, gpu.queue, target.texture.get(), w, h);
    if (px.size() != size_t{4} * w * h) return std::nullopt;
    std::vector<uint8_t> counts(px.size() / 4);
    for (size_t i = 0; i < counts.size(); ++i) counts[i] = px[i * 4];
    return summarize_overdraw(std::move(counts));
}

std::vector<uint8_t> overdraw_colors(std::span<const uint8_t> counts) {
    std::vector<uint8_t> out;
    out.reserve(counts.size() * 4);
    for (const uint32_t count : counts) {
        const size_t low = std::min<size_t>(count / STEPS_PER_COLOR, RAMP.size() - 1);
        const size_t high = std::min<size_t>(low + 1, RAMP.size() - 1);
        const uint32_t part = count % STEPS_PER_COLOR;
        for (size_t c = 0; c < 3; ++c)
            out.push_back(static_cast<uint8_t>(
                (RAMP[low][c] * (STEPS_PER_COLOR - part) + RAMP[high][c] * part) / STEPS_PER_COLOR));
        out.push_back(255);
    }
    return out;
}

} // namespace renderload
