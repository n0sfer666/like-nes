#include "field_make.hpp"
#include "gpu_util.hpp"
#include "pass_golden.hpp"
#include "render_capture.hpp"

namespace pass_golden {
namespace {

constexpr const char* INVERT_WGSL = R"(
@group(0) @binding(0) var frame: texture_2d<f32>;

@vertex fn vs(@builtin(vertex_index) i: u32) -> @builtin(position) vec4<f32> {
    let corner = vec2<f32>(f32((i << 1u) & 2u), f32(i & 2u));
    return vec4<f32>(corner * 2.0 - 1.0, 0.0, 1.0);
}

@fragment fn fs(@builtin(position) at: vec4<f32>) -> @location(0) vec4<f32> {
    let color = textureLoad(frame, vec2<i32>(at.xy), 0);
    return vec4<f32>(1.0 - color.rgb, color.a);
}
)";

} // namespace

Canvas::Canvas(const GpuContext& gpu, const render::PassFormat& format, bool readable) : gpu_(gpu) {
    WGPUTextureDescriptor td = {};
    td.dimension = WGPUTextureDimension_2D;
    td.size = WGPUExtent3D{SIDE, SIDE, 1};
    td.format = format.color;
    td.mipLevelCount = 1;
    td.sampleCount = 1;
    td.usage = WGPUTextureUsage_RenderAttachment;
    if (readable) td.usage |= WGPUTextureUsage_CopySrc;
    color_ = wgpuDeviceCreateTexture(gpu.device, &td);
    color_view_ = wgpuTextureCreateView(color_, nullptr);
    if (!format.deep()) return;
    td.format = format.depth;
    td.usage = WGPUTextureUsage_RenderAttachment;
    depth_ = wgpuDeviceCreateTexture(gpu.device, &td);
    depth_view_ = wgpuTextureCreateView(depth_, nullptr);
}

Canvas::~Canvas() {
    if (depth_view_) wgpuTextureViewRelease(depth_view_);
    if (depth_) wgpuTextureRelease(depth_);
    wgpuTextureViewRelease(color_view_);
    wgpuTextureRelease(color_);
}

render::FrameTarget Canvas::target() const {
    return {.texture = color_, .color = color_view_, .depth = depth_view_, .clear = {0, 0, 0, 1}};
}

void Canvas::submit(const Record& record) const {
    WGPUCommandEncoder encoder = wgpuDeviceCreateCommandEncoder(gpu_.device, nullptr);
    record(encoder);
    WGPUCommandBuffer commands = wgpuCommandEncoderFinish(encoder, nullptr);
    wgpuQueueSubmit(gpu_.queue, 1, &commands);
    wgpuCommandBufferRelease(commands);
    wgpuCommandEncoderRelease(encoder);
}

Frame Canvas::read() const { return capture::readback_rgba(gpu_.device, gpu_.queue, color_, SIDE, SIDE); }

Invert::Invert(const GpuContext& gpu, WGPUTextureFormat format) : device_(gpu.device) {
    WGPUShaderModule shader = make_shader(device_, INVERT_WGSL);
    WGPUColorTargetState color = {};
    color.format = format;
    color.writeMask = WGPUColorWriteMask_All;
    WGPUFragmentState fragment = {};
    fragment.module = shader;
    fragment.entryPoint = "fs";
    fragment.targetCount = 1;
    fragment.targets = &color;
    WGPURenderPipelineDescriptor desc = {};
    desc.vertex.module = shader;
    desc.vertex.entryPoint = "vs";
    desc.primitive.topology = WGPUPrimitiveTopology_TriangleList;
    desc.multisample.count = 1;
    desc.multisample.mask = 0xffffffffu;
    desc.fragment = &fragment;
    pipeline_ = wgpuDeviceCreateRenderPipeline(device_, &desc);
    layout_ = wgpuRenderPipelineGetBindGroupLayout(pipeline_, 0);
    wgpuShaderModuleRelease(shader);
}

Invert::~Invert() {
    wgpuBindGroupLayoutRelease(layout_);
    wgpuRenderPipelineRelease(pipeline_);
}

void Invert::draw(const render::PassContext& context) const {
    WGPUBindGroupEntry entry = {};
    entry.textureView = context.frame;
    WGPUBindGroupDescriptor desc = {};
    desc.layout = layout_;
    desc.entryCount = 1;
    desc.entries = &entry;
    WGPUBindGroup group = wgpuDeviceCreateBindGroup(device_, &desc);
    WGPURenderPassEncoder pass = context.begin();
    wgpuRenderPassEncoderSetPipeline(pass, pipeline_);
    wgpuRenderPassEncoderSetBindGroup(pass, 0, group, 0, nullptr);
    wgpuRenderPassEncoderDraw(pass, 3, 1, 0, 0);
    wgpuRenderPassEncoderEnd(pass);
    wgpuRenderPassEncoderRelease(pass);
    wgpuBindGroupRelease(group);
}

render::FrameDraws draws_of(const Scene& scene) {
    const mesh_golden::Stage& s = scene.stage;
    return {s.quads, s.field_renderer, s.renderer, std::span(s.runs).first(s.built)};
}

bool box(Scene& scene, int16_t layer, float x, float y, float half_x, float half_y, uint32_t rgba) {
    return scene.stage.fields.push(scene.stage.draws, layer, render::field_rect({}, half_x, half_y), {{x, y}},
                                   {.fill = render::paint_solid(rgba)});
}

Shot shoot(const Canvas& canvas, const Scene& scene, std::span<const render::GamePass> passes, render::FrameCopy& copy) {
    Shot shot;
    canvas.submit([&](WGPUCommandEncoder encoder) {
        shot.count = render::draw_frame(encoder, canvas.target(), draws_of(scene), passes, copy);
    });
    shot.pixels = canvas.read();
    return shot;
}

} // namespace pass_golden
