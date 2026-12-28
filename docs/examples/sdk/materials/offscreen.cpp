#include "offscreen.hpp"

#include "render_capture.hpp"

std::vector<uint8_t> draw_offscreen(const GpuContext& gpu, const render::QuadRenderer& renderer,
                                    std::span<const render::QuadRun> runs, uint32_t width, uint32_t height) {
    WGPUTextureDescriptor target = {};
    target.dimension = WGPUTextureDimension_2D;
    target.size = WGPUExtent3D{width, height, 1};
    target.format = WGPUTextureFormat_RGBA8Unorm;
    target.mipLevelCount = 1;
    target.sampleCount = 1;
    target.usage = WGPUTextureUsage_RenderAttachment | WGPUTextureUsage_CopySrc;
    WGPUTexture texture = wgpuDeviceCreateTexture(gpu.device, &target);
    WGPUTextureView view = wgpuTextureCreateView(texture, nullptr);

    WGPURenderPassColorAttachment color = {};
    color.view = view;
    color.loadOp = WGPULoadOp_Clear;
    color.storeOp = WGPUStoreOp_Store;
    WGPURenderPassDescriptor pass_desc = {};
    pass_desc.colorAttachmentCount = 1;
    pass_desc.colorAttachments = &color;
    WGPUCommandEncoder encoder = wgpuDeviceCreateCommandEncoder(gpu.device, nullptr);
    WGPURenderPassEncoder pass = wgpuCommandEncoderBeginRenderPass(encoder, &pass_desc);
    renderer.draw(pass, runs);
    wgpuRenderPassEncoderEnd(pass);
    WGPUCommandBuffer commands = wgpuCommandEncoderFinish(encoder, nullptr);
    wgpuQueueSubmit(gpu.queue, 1, &commands);
    wgpuCommandBufferRelease(commands);
    wgpuRenderPassEncoderRelease(pass);
    wgpuCommandEncoderRelease(encoder);

    std::vector<uint8_t> pixels = capture::readback_rgba(gpu.device, gpu.queue, texture, width, height);
    wgpuTextureViewRelease(view);
    wgpuTextureRelease(texture);
    return pixels;
}
