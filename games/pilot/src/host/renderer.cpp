#include "renderer.hpp"

#include "pilot_session.hpp"

#include <GLFW/glfw3.h>

#include <cmath>
#include <cstdio>
#include <span>

#include "viewport_fit.hpp"

namespace pilot {
namespace {

using framework::graphics::PixelSize;
using framework::graphics::ViewportFit;
constexpr PixelSize ZONE{640, 360};
constexpr uint32_t QUAD_CAPACITY = 16384;

float as_float(fix32 v) { return static_cast<float>(v.to_double()); }

void append(std::vector<render::Quad>& quads, float x, float y, float w, float h, uint32_t color) {
    if (w <= 0 || h <= 0 || quads.size() >= QUAD_CAPACITY) return;
    render::Quad q;
    q.x = x; q.y = y; q.w = w; q.h = h; q.tw = 1; q.th = 1; q.rgba = color;
    quads.push_back(q);
}

void make_quads(const std::vector<DrawRect>& rects, const ViewportFit& fit,
                std::vector<render::Quad>& quads) {
    using framework::graphics::world_to_screen;
    const framework::Vec2 center{fix32::from_int(ZONE.w / 2), fix32::from_int(ZONE.h / 2)};
    const float scale = as_float(fit.view.zoom);
    quads.clear();
    const auto& shown = fit.shown;
    append(quads, static_cast<float>(shown.x), static_cast<float>(shown.y),
           static_cast<float>(shown.w), static_cast<float>(shown.h), 0x303238ff);
    for (const DrawRect& r : rects) {
        if (r.w <= 0 || r.h <= 0) continue;
        const auto p = world_to_screen(fit.view, center,
                                       {fix32::from_int(r.x), fix32::from_int(r.y)});
        const float x = as_float(p.x), y = as_float(p.y);
        const float w = static_cast<float>(r.w) * scale, h = static_cast<float>(r.h) * scale;
        if (!r.outline) { append(quads, x, y, w, h, r.rgba); continue; }
        append(quads, x, y, w, scale, r.rgba);
        append(quads, x, y + h - scale, w, scale, r.rgba);
        append(quads, x, y + scale, scale, h - 2 * scale, r.rgba);
        append(quads, x + w - scale, y + scale, scale, h - 2 * scale, r.rgba);
    }
}

WGPUColor background(WGPUTextureFormat target) {
    const double v = render::quad_target_srgb(target) ? std::pow((0.08 + 0.055) / 1.055, 2.4) : 0.08;
    return {v, v, v, 1.0};
}

} // namespace

bool DesktopRenderer::init(WGPUSurface surface, GpuContext& gpu, uint32_t width, uint32_t height) {
    const WGPUTextureFormat format = configure_surface(surface, gpu.adapter, gpu.device, width, height);
    if (format == WGPUTextureFormat_Undefined || !renderer_.init(gpu.device, gpu.queue, format, QUAD_CAPACITY)) {
        std::fprintf(stderr, "[pilot] could not initialize surface renderer\n");
        return false;
    }
    constexpr uint8_t white[4] = {255, 255, 255, 255};
    if (!renderer_.add_texture(white, 1, 1)) {
        std::fprintf(stderr, "[pilot] could not create solid render texture\n");
        return false;
    }
    surface_ = {surface, format, width, height};
    rects_.reserve(512);
    quads_.reserve(1024);
    return true;
}

bool DesktopRenderer::draw(GLFWwindow* window, GpuContext& gpu, Session& game, bool boxes) {
    int width = 0, height = 0;
    glfwGetFramebufferSize(window, &width, &height);
    if (width <= 0 || height <= 0) return true;
    if (surface_.width != static_cast<uint32_t>(width) || surface_.height != static_cast<uint32_t>(height)) {
        surface_.width = static_cast<uint32_t>(width);
        surface_.height = static_cast<uint32_t>(height);
        reconfigure_surface(surface_, gpu.device);
    }
    return draw_current(gpu, game, boxes);
}

bool DesktopRenderer::draw_current(GpuContext& gpu, Session& game, bool boxes) {
    const SurfaceFrame frame = acquire_frame(surface_, gpu, "pilot", warned_);
    if (frame.quit) return false;
    if (!frame.texture) return true;

    const PixelSize screen{surface_.width, surface_.height};
    const PixelSize limit{game.view_limit_w(), game.view_limit_h()};
    const ViewportFit fit = framework::graphics::viewport_fit(screen, ZONE, limit);
    if (fit.scale == 0 || !fit.view.screen_half.x.raw || !fit.view.screen_half.y.raw) {
        std::fprintf(stderr, "[pilot] invalid render viewport\n");
        wgpuTextureRelease(frame.texture);
        return false;
    }
    game.draw(boxes, rects_);
    make_quads(rects_, fit, quads_);
    if (quads_.size() >= QUAD_CAPACITY || !renderer_.upload(quads_, screen.w, screen.h)) {
        std::fprintf(stderr, "[pilot] render quad capacity exceeded or upload failed\n");
        wgpuTextureRelease(frame.texture);
        return false;
    }

    WGPUTextureView view = wgpuTextureCreateView(frame.texture, nullptr);
    WGPUCommandEncoderDescriptor encoder_desc = {};
    WGPUCommandEncoder encoder = wgpuDeviceCreateCommandEncoder(gpu.device, &encoder_desc);
    if (!view || !encoder) {
        std::fprintf(stderr, "[pilot] could not create render frame resources\n");
        if (encoder) wgpuCommandEncoderRelease(encoder);
        if (view) wgpuTextureViewRelease(view);
        wgpuTextureRelease(frame.texture);
        return false;
    }
    WGPURenderPassColorAttachment color = {};
    color.view = view; color.loadOp = WGPULoadOp_Clear; color.storeOp = WGPUStoreOp_Store;
    color.clearValue = background(surface_.format);
    WGPURenderPassDescriptor desc = {};
    desc.colorAttachmentCount = 1; desc.colorAttachments = &color;
    WGPURenderPassEncoder pass = wgpuCommandEncoderBeginRenderPass(encoder, &desc);
    const render::QuadRun run{0, static_cast<uint32_t>(quads_.size()), 0};
    if (pass) {
        const auto& shown = fit.shown;
        wgpuRenderPassEncoderSetScissorRect(pass, static_cast<uint32_t>(shown.x),
                                          static_cast<uint32_t>(shown.y), shown.w, shown.h);
        renderer_.draw(pass, std::span<const render::QuadRun>(&run, 1));
        wgpuRenderPassEncoderEnd(pass);
        wgpuRenderPassEncoderRelease(pass);
    }
    WGPUCommandBufferDescriptor command_desc = {};
    WGPUCommandBuffer command = wgpuCommandEncoderFinish(encoder, &command_desc);
    if (!pass || !command) {
        std::fprintf(stderr, "[pilot] could not record render commands\n");
        if (command) wgpuCommandBufferRelease(command);
        wgpuCommandEncoderRelease(encoder);
        wgpuTextureViewRelease(view);
        wgpuTextureRelease(frame.texture);
        return false;
    }
    wgpuQueueSubmit(gpu.queue, 1, &command);
    wgpuSurfacePresent(surface_.surface);
    wgpuCommandBufferRelease(command);
    wgpuCommandEncoderRelease(encoder);
    wgpuTextureViewRelease(view);
    wgpuTextureRelease(frame.texture);
    return true;
}

void DesktopRenderer::shutdown() { renderer_.shutdown(); }

} // namespace pilot
