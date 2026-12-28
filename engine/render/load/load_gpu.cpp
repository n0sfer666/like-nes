#include "load_gpu.hpp"

namespace renderload {

Target make_target(WGPUDevice device, uint32_t w, uint32_t h, WGPUTextureFormat format) {
    WGPUTextureDescriptor td = {};
    td.dimension = WGPUTextureDimension_2D;
    td.size = WGPUExtent3D{w, h, 1};
    td.format = format;
    td.mipLevelCount = 1;
    td.sampleCount = 1;
    td.usage = WGPUTextureUsage_RenderAttachment | WGPUTextureUsage_TextureBinding |
               WGPUTextureUsage_CopySrc;
    Target target;
    target.texture.reset(wgpuDeviceCreateTexture(device, &td));
    if (target.texture) target.view.reset(wgpuTextureCreateView(target.texture.get(), nullptr));
    return target;
}

Buffer make_filled_buffer(const GpuContext& gpu, WGPUBufferUsageFlags usage, const void* data,
                          size_t bytes) {
    WGPUBufferDescriptor bd = {};
    bd.usage = usage | WGPUBufferUsage_CopyDst;
    bd.size = bytes;
    Buffer buffer(wgpuDeviceCreateBuffer(gpu.device, &bd));
    if (buffer) wgpuQueueWriteBuffer(gpu.queue, buffer.get(), 0, data, bytes);
    return buffer;
}

void render_pass(WGPUCommandEncoder enc, WGPUTextureView target,
                 const WGPURenderPassTimestampWrites* stamp, const RecordPass& record) {
    WGPURenderPassColorAttachment att = {};
    att.view = target;
    att.loadOp = WGPULoadOp_Clear;
    att.storeOp = WGPUStoreOp_Store;
    WGPURenderPassDescriptor pd = {};
    pd.colorAttachmentCount = 1;
    pd.colorAttachments = &att;
    pd.timestampWrites = stamp;
    WGPURenderPassEncoder pass = wgpuCommandEncoderBeginRenderPass(enc, &pd);
    record(pass);
    wgpuRenderPassEncoderEnd(pass);
    wgpuRenderPassEncoderRelease(pass);
}

void submit(const GpuContext& gpu, const RecordFrame& record) {
    WGPUCommandEncoder enc = wgpuDeviceCreateCommandEncoder(gpu.device, nullptr);
    record(enc);
    WGPUCommandBuffer cmd = wgpuCommandEncoderFinish(enc, nullptr);
    wgpuQueueSubmit(gpu.queue, 1, &cmd);
    wgpuCommandBufferRelease(cmd);
    wgpuCommandEncoderRelease(enc);
}

} // namespace renderload
