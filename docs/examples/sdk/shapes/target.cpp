#include "target.hpp"

#include "render_capture.hpp"

Target::Target(const GpuContext& gpu, const render::PassFormat& format, uint32_t width, uint32_t height)
    : gpu_(gpu), width_(width), height_(height) {
    // docs:begin(textures)
    WGPUTextureDescriptor desc = {};
    desc.dimension = WGPUTextureDimension_2D;
    desc.size = WGPUExtent3D{width, height, 1};
    desc.mipLevelCount = 1;
    desc.sampleCount = 1;
    desc.format = format.color;
    desc.usage = WGPUTextureUsage_RenderAttachment | WGPUTextureUsage_CopySrc;
    color_ = wgpuDeviceCreateTexture(gpu.device, &desc);
    desc.format = format.depth;
    desc.usage = WGPUTextureUsage_RenderAttachment;
    depth_ = wgpuDeviceCreateTexture(gpu.device, &desc);
    // docs:end(textures)
    color_view_ = wgpuTextureCreateView(color_, nullptr);
    depth_view_ = wgpuTextureCreateView(depth_, nullptr);
}

Target::~Target() {
    wgpuTextureViewRelease(depth_view_);
    wgpuTextureViewRelease(color_view_);
    wgpuTextureRelease(depth_);
    wgpuTextureRelease(color_);
}

render::FrameTarget Target::frame() const {
    // docs:begin(target)
    return {.texture = color_, .color = color_view_, .depth = depth_view_, .clear = {0, 0, 0, 1}};
    // docs:end(target)
}

void Target::submit(const std::function<void(WGPUCommandEncoder)>& record) const {
    WGPUCommandEncoder encoder = wgpuDeviceCreateCommandEncoder(gpu_.device, nullptr);
    record(encoder);
    WGPUCommandBuffer commands = wgpuCommandEncoderFinish(encoder, nullptr);
    wgpuQueueSubmit(gpu_.queue, 1, &commands);
    wgpuCommandBufferRelease(commands);
    wgpuCommandEncoderRelease(encoder);
}

std::vector<uint8_t> Target::read() const {
    return capture::readback_rgba(gpu_.device, gpu_.queue, color_, width_, height_);
}
