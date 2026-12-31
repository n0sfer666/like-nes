#include "tick_scale.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <thread>

#include "pass_times.hpp"

namespace render {
namespace {

using Clock = std::chrono::steady_clock;
constexpr uint32_t WARM_UP = 10, ATTEMPTS = 4;

struct ClockPair {
    uint64_t tick = 0;
    Clock::time_point cpu;
};

class EmptyPass {
public:
    EmptyPass(WGPUDevice device, WGPUQueue queue) : device_(device), queue_(queue) {
        WGPUTextureDescriptor td = {};
        td.dimension = WGPUTextureDimension_2D;
        td.size = WGPUExtent3D{4, 4, 1};
        td.format = WGPUTextureFormat_RGBA8Unorm;
        td.mipLevelCount = 1;
        td.sampleCount = 1;
        td.usage = WGPUTextureUsage_RenderAttachment;
        texture_ = wgpuDeviceCreateTexture(device, &td);
        view_ = wgpuTextureCreateView(texture_, nullptr);
    }
    EmptyPass(const EmptyPass&) = delete;
    EmptyPass& operator=(const EmptyPass&) = delete;
    ~EmptyPass() {
        wgpuTextureViewRelease(view_);
        wgpuTextureRelease(texture_);
    }

    void submit(const WGPURenderPassTimestampWrites* stamp) const {
        WGPURenderPassColorAttachment color = {};
        color.view = view_;
        color.loadOp = WGPULoadOp_Clear;
        color.storeOp = WGPUStoreOp_Store;
        WGPURenderPassDescriptor pd = {};
        pd.colorAttachmentCount = 1;
        pd.colorAttachments = &color;
        pd.timestampWrites = stamp;
        WGPUCommandEncoder enc = wgpuDeviceCreateCommandEncoder(device_, nullptr);
        WGPURenderPassEncoder pass = wgpuCommandEncoderBeginRenderPass(enc, &pd);
        wgpuRenderPassEncoderEnd(pass);
        WGPUCommandBuffer cmd = wgpuCommandEncoderFinish(enc, nullptr);
        wgpuQueueSubmit(queue_, 1, &cmd);
        wgpuCommandBufferRelease(cmd);
        wgpuRenderPassEncoderRelease(pass);
        wgpuCommandEncoderRelease(enc);
    }

private:
    WGPUDevice device_;
    WGPUQueue queue_;
    WGPUTexture texture_ = nullptr;
    WGPUTextureView view_ = nullptr;
};

std::optional<ClockPair> shoot(const EmptyPass& empty, TickSlot& slot) {
    ClockPair out;
    for (uint32_t i = 0; i < WARM_UP; ++i) {
        slot.open();
        empty.submit(slot.stamp());
        if (!slot.wait()) return std::nullopt;
        out = {std::ranges::max(slot.ticks()), Clock::now()};
        slot.close();
    }
    if (out.tick == 0) return std::nullopt;
    return out;
}

double ratio_between(const ClockPair& a, const ClockPair& b) {
    if (b.tick <= a.tick) return 0;
    return std::chrono::duration<double, std::nano>(b.cpu - a.cpu).count() / static_cast<double>(b.tick - a.tick);
}

} // namespace

std::optional<double> ns_per_tick(WGPUDevice device, WGPUQueue queue, TickSlot& slot, uint32_t pause_ms) {
    const EmptyPass empty(device, queue);
    for (uint32_t attempt = 0; attempt < ATTEMPTS; ++attempt, pause_ms *= 2) {
        std::array<ClockPair, 3> marks;
        for (std::size_t i = 0; i < marks.size(); ++i) {
            if (i > 0) std::this_thread::sleep_for(std::chrono::milliseconds(pause_ms));
            const std::optional<ClockPair> mark = shoot(empty, slot);
            if (!mark) return std::nullopt;
            marks[i] = *mark;
        }
        const auto ratio = steady_ratio(ratio_between(marks[0], marks[1]), ratio_between(marks[1], marks[2]));
        if (ratio) return ratio;
    }
    return std::nullopt;
}

} // namespace render
