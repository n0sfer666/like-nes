#include "probe_offscreen.hpp"

#include <cstdlib>

#include "render_capture.hpp"

namespace probe {

std::vector<uint8_t> offscreen(const GpuContext& gpu, const std::function<void(WGPURenderPassEncoder)>& draw) {
    WGPUTextureDescriptor desc = {};
    desc.dimension = WGPUTextureDimension_2D;
    desc.size = WGPUExtent3D{SIDE, SIDE, 1};
    desc.format = WGPUTextureFormat_RGBA8Unorm;
    desc.mipLevelCount = 1;
    desc.sampleCount = 1;
    desc.usage = WGPUTextureUsage_RenderAttachment | WGPUTextureUsage_CopySrc;
    WGPUTexture texture = wgpuDeviceCreateTexture(gpu.device, &desc);
    WGPUTextureView view = wgpuTextureCreateView(texture, nullptr);
    WGPURenderPassColorAttachment color = {};
    color.view = view;
    color.loadOp = WGPULoadOp_Clear;
    color.storeOp = WGPUStoreOp_Store;
    color.clearValue = {0, 0, 0, 1};
    WGPURenderPassDescriptor pass_desc = {};
    pass_desc.colorAttachmentCount = 1;
    pass_desc.colorAttachments = &color;
    WGPUCommandEncoder encoder = wgpuDeviceCreateCommandEncoder(gpu.device, nullptr);
    WGPURenderPassEncoder pass = wgpuCommandEncoderBeginRenderPass(encoder, &pass_desc);
    draw(pass);
    wgpuRenderPassEncoderEnd(pass);
    WGPUCommandBuffer commands = wgpuCommandEncoderFinish(encoder, nullptr);
    wgpuQueueSubmit(gpu.queue, 1, &commands);
    wgpuCommandBufferRelease(commands);
    wgpuRenderPassEncoderRelease(pass);
    wgpuCommandEncoderRelease(encoder);
    std::vector<uint8_t> px = capture::readback_rgba(gpu.device, gpu.queue, texture, SIDE, SIDE);
    wgpuTextureViewRelease(view);
    wgpuTextureRelease(texture);
    return px;
}

bool is(const std::vector<uint8_t>& px, uint32_t x, uint32_t y, int r, int g, int b) {
    const std::size_t at = (std::size_t{y} * SIDE + x) * 4;
    if (px.size() < at + 4) return false;
    return std::abs(px[at] - r) <= 2 && std::abs(px[at + 1] - g) <= 2 && std::abs(px[at + 2] - b) <= 2;
}

} // namespace probe
