#include "frame_copy.hpp"

namespace render {
namespace {

WGPUExtent3D size_of(WGPUTexture texture) {
    return {wgpuTextureGetWidth(texture), wgpuTextureGetHeight(texture), 1};
}

} // namespace

void FrameCopy::init(WGPUDevice device) {
    shutdown();
    device_ = device;
}

void FrameCopy::drop() {
    if (view_) wgpuTextureViewRelease(view_);
    if (texture_) wgpuTextureRelease(texture_);
    view_ = nullptr;
    texture_ = nullptr;
}

void FrameCopy::shutdown() {
    drop();
    device_ = nullptr;
}

bool FrameCopy::fits(WGPUTexture frame) const {
    return texture_ && wgpuTextureGetWidth(texture_) == wgpuTextureGetWidth(frame) &&
           wgpuTextureGetHeight(texture_) == wgpuTextureGetHeight(frame) &&
           wgpuTextureGetFormat(texture_) == wgpuTextureGetFormat(frame);
}

WGPUTextureView FrameCopy::take(WGPUCommandEncoder encoder, WGPUTexture frame) {
    if (!device_ || !frame || (wgpuTextureGetUsage(frame) & WGPUTextureUsage_CopySrc) == 0) return nullptr;
    const WGPUExtent3D size = size_of(frame);
    if (!fits(frame)) {
        drop();
        WGPUTextureDescriptor td = {};
        td.label = "like-nes-frame-copy";
        td.dimension = WGPUTextureDimension_2D;
        td.size = size;
        td.format = wgpuTextureGetFormat(frame);
        td.mipLevelCount = 1;
        td.sampleCount = 1;
        td.usage = WGPUTextureUsage_TextureBinding | WGPUTextureUsage_CopyDst;
        texture_ = wgpuDeviceCreateTexture(device_, &td);
        view_ = texture_ ? wgpuTextureCreateView(texture_, nullptr) : nullptr;
    }
    if (!view_) return nullptr;
    WGPUImageCopyTexture from = {}, to = {};
    from.texture = frame;
    to.texture = texture_;
    from.aspect = to.aspect = WGPUTextureAspect_All;
    wgpuCommandEncoderCopyTextureToTexture(encoder, &from, &to, &size);
    return view_;
}

} // namespace render
