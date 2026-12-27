#pragma once
#include <webgpu/webgpu.h>

#include <array>
#include <cstddef>
#include <cstdint>

namespace render {

inline bool srgb_format(WGPUTextureFormat target) {
    return target == WGPUTextureFormat_RGBA8UnormSrgb || target == WGPUTextureFormat_BGRA8UnormSrgb;
}

inline std::array<WGPUVertexAttribute, 5> quad_attributes() {
    std::array<WGPUVertexAttribute, 5> a = {};
    a[0].format = WGPUVertexFormat_Float32x4; a[0].offset = 0;  a[0].shaderLocation = 0;
    a[1].format = WGPUVertexFormat_Float32x4; a[1].offset = 16; a[1].shaderLocation = 1;
    a[2].format = WGPUVertexFormat_Uint32;    a[2].offset = 32; a[2].shaderLocation = 2;
    a[3].format = WGPUVertexFormat_Uint32;    a[3].offset = 36; a[3].shaderLocation = 3;
    a[4].format = WGPUVertexFormat_Float32x2; a[4].offset = 40; a[4].shaderLocation = 4;
    return a;
}

inline WGPUBindGroupLayout make_quad_layout(WGPUDevice device) {
    WGPUBindGroupLayoutEntry e[2] = {};
    e[0].binding = 0; e[0].visibility = WGPUShaderStage_Vertex;
    e[0].buffer.type = WGPUBufferBindingType_Uniform;
    e[0].buffer.minBindingSize = 16;
    e[1].binding = 1; e[1].visibility = WGPUShaderStage_Fragment;
    e[1].texture.sampleType = WGPUTextureSampleType_Float;
    e[1].texture.viewDimension = WGPUTextureViewDimension_2D;
    WGPUBindGroupLayoutDescriptor d = {};
    d.entryCount = 2; d.entries = e;
    return wgpuDeviceCreateBindGroupLayout(device, &d);
}

inline WGPUTexture make_rgba8_texture(WGPUDevice device, WGPUQueue queue, WGPUTextureFormat format,
                                      const uint8_t* rgba, uint32_t w, uint32_t h) {
    WGPUTextureDescriptor td = {};
    td.dimension = WGPUTextureDimension_2D;
    td.size = WGPUExtent3D{w, h, 1};
    td.format = format;
    td.mipLevelCount = 1;
    td.sampleCount = 1;
    td.usage = WGPUTextureUsage_TextureBinding | WGPUTextureUsage_CopyDst;
    WGPUTexture texture = wgpuDeviceCreateTexture(device, &td);
    if (texture == nullptr) return nullptr;
    WGPUImageCopyTexture dst = {};
    dst.texture = texture;
    dst.aspect = WGPUTextureAspect_All;
    WGPUTextureDataLayout layout = {};
    layout.bytesPerRow = 4 * w;
    layout.rowsPerImage = h;
    wgpuQueueWriteTexture(queue, &dst, rgba, std::size_t{4} * w * h, &layout, &td.size);
    return texture;
}

} // namespace render
