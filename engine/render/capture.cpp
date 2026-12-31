#include "render_capture.hpp"

#include "gpu_wait.hpp"
#include "renderer.hpp"

#include <webgpu/wgpu.h>

#include <cmath>
#include <cstdio>
#include <cstring>
#include <memory>
#include <utility>

#include "stb_image.h"
#include "stb_image_write.h"

namespace {

constexpr uint32_t align256(uint32_t v) { return (v + 255u) & ~255u; }

struct MapState {
    bool done = false;
    bool ok = false;
    std::shared_ptr<MapState> self;
};

} // namespace

namespace capture {

std::vector<uint8_t> render_offscreen(WGPUDevice device, WGPUQueue queue, Renderer& renderer,
                                      const SceneSnapshot& snap, uint32_t w, uint32_t h) {
    WGPUTextureDescriptor td = {};
    td.dimension = WGPUTextureDimension_2D;
    td.size = WGPUExtent3D{w, h, 1};
    td.format = WGPUTextureFormat_RGBA8Unorm;
    td.mipLevelCount = 1; td.sampleCount = 1;
    td.usage = WGPUTextureUsage_RenderAttachment | WGPUTextureUsage_CopySrc;
    WGPUTexture tex = wgpuDeviceCreateTexture(device, &td);
    WGPUTextureView view = wgpuTextureCreateView(tex, nullptr);

    renderer.render(snap, view);

    std::vector<uint8_t> out = readback_rgba(device, queue, tex, w, h);
    wgpuTextureViewRelease(view);
    wgpuTextureRelease(tex);
    return out;
}

std::vector<uint8_t> readback_rgba(WGPUDevice device, WGPUQueue queue, WGPUTexture tex,
                                   uint32_t w, uint32_t h) {
    const uint32_t row = w * 4;
    const uint32_t padded = align256(row);
    WGPUBufferDescriptor bd = {};
    bd.usage = WGPUBufferUsage_CopyDst | WGPUBufferUsage_MapRead;
    bd.size = static_cast<uint64_t>(padded) * h;
    WGPUBuffer buf = wgpuDeviceCreateBuffer(device, &bd);

    WGPUCommandEncoder enc = wgpuDeviceCreateCommandEncoder(device, nullptr);
    WGPUImageCopyTexture src = {};
    src.texture = tex; src.mipLevel = 0; src.aspect = WGPUTextureAspect_All;
    WGPUImageCopyBuffer dst = {};
    dst.buffer = buf;
    dst.layout.offset = 0; dst.layout.bytesPerRow = padded; dst.layout.rowsPerImage = h;
    WGPUExtent3D ext = {w, h, 1};
    wgpuCommandEncoderCopyTextureToBuffer(enc, &src, &dst, &ext);
    WGPUCommandBuffer cmd = wgpuCommandEncoderFinish(enc, nullptr);
    wgpuQueueSubmit(queue, 1, &cmd);
    wgpuCommandBufferRelease(cmd);
    wgpuCommandEncoderRelease(enc);

    const auto ms = std::make_shared<MapState>();
    ms->self = ms;
    wgpuBufferMapAsync(buf, WGPUMapMode_Read, 0, bd.size,
        [](WGPUBufferMapAsyncStatus status, void* ud) {
            const std::shared_ptr<MapState> s = std::move(static_cast<MapState*>(ud)->self);
            s->done = true;
            s->ok = status == WGPUBufferMapAsyncStatus_Success;
        }, ms.get());
    while (!ms->done && render::wait_idle(device)) {}

    std::vector<uint8_t> out;
    if (ms->ok) {
        const uint8_t* mapped = static_cast<const uint8_t*>(
            wgpuBufferGetConstMappedRange(buf, 0, bd.size));
        out.resize(static_cast<size_t>(row) * h);
        for (uint32_t y = 0; y < h; ++y)
            std::memcpy(&out[static_cast<size_t>(y) * row], mapped + static_cast<size_t>(y) * padded, row);
        wgpuBufferUnmap(buf);
    }

    wgpuBufferRelease(buf);
    return out; // tex/view принадлежат вызывающему
}

bool write_png(const char* path, const std::vector<uint8_t>& rgba, uint32_t w, uint32_t h) {
    return stbi_write_png(path, static_cast<int>(w), static_cast<int>(h), 4, rgba.data(), static_cast<int>(w * 4)) != 0;
}

bool read_png(const char* path, std::vector<uint8_t>& out, uint32_t& w, uint32_t& h) {
    int iw = 0, ih = 0, ch = 0;
    unsigned char* data = stbi_load(path, &iw, &ih, &ch, 4);
    if (!data) return false;
    w = static_cast<uint32_t>(iw); h = static_cast<uint32_t>(ih);
    out.assign(data, data + static_cast<size_t>(iw) * ih * 4);
    stbi_image_free(data);
    return true;
}

DiffResult compare(const std::vector<uint8_t>& a, const std::vector<uint8_t>& b,
                   double per_pixel_eps, double frac_tolerance, double max_abs_cap) {
    DiffResult r = {0, 0, 0, false};
    if (a.size() != b.size() || a.empty() || a.size() % 4 != 0) return r;
    const size_t pixels = a.size() / 4;
    double sum = 0; size_t px_over = 0;
    for (size_t p = 0; p < pixels; ++p) {
        double pmax = 0;
        for (size_t c = 0; c < 4; ++c) {
            const size_t i = p * 4 + c;
            const double d = std::fabs(static_cast<double>(a[i]) - static_cast<double>(b[i])) / 255.0;
            sum += d;
            if (d > r.max_abs) r.max_abs = d;
            if (d > pmax) pmax = d;
        }
        if (pmax > per_pixel_eps) ++px_over;
    }
    r.mean_abs = sum / a.size();
    r.frac_over = static_cast<double>(px_over) / pixels;
    r.pass = r.frac_over <= frac_tolerance && r.max_abs <= max_abs_cap;
    return r;
}

} // namespace capture
