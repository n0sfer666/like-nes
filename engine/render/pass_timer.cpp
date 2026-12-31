#include "pass_timer.hpp"

#include <webgpu/wgpu.h>

#include <algorithm>
#include <optional>
#include <string_view>

#include "pass_times.hpp"
#include "tick_scale.hpp"

namespace render {

bool PassTimer::init(WGPUDevice device, WGPUQueue queue, uint32_t passes, uint32_t pause_ms) {
    shutdown();
    device_ = device;
    for (Frame& frame : frames_) {
        if (!frame.slot.init(device, queue, passes)) {
            shutdown();
            return false;
        }
        frame.names.resize(passes);
    }
    written_ticks_.resize(std::size_t{passes} * 2);
    written_.resize(passes);
    passes_ms_.resize(passes);
    times_.reserve(passes);
    TickSlot scale;
    if (scale.init(device, queue, 1)) ns_per_tick_ = render::ns_per_tick(device, queue, scale, pause_ms).value_or(0);
    if (!on()) shutdown();
    return on();
}

void PassTimer::shutdown() {
    for (Frame& frame : frames_) {
        frame.slot.shutdown();
        frame.names.clear();
        frame.last = 0;
    }
    device_ = nullptr;
    recorded_ = nullptr;
    next_ = unmeasured_ = 0;
    busy_until_ = 0;
    ns_per_tick_ = frame_ms_ = 0;
    written_ticks_.clear();
    written_.clear();
    passes_ms_.clear();
    times_.clear();
}

void PassTimer::begin_frame() {
    unmeasured_ = 0;
    if (!on()) return;
    wgpuDevicePoll(device_, false, nullptr);
    for (uint32_t i = 0; i < FRAMES; ++i) collect(frames_[(next_ + i) % FRAMES]);
    if (!recorded_ && frames_[next_].slot.free()) {
        recorded_ = &frames_[next_];
        next_ = (next_ + 1) % FRAMES;
    }
    if (recorded_) recorded_->slot.open();
}

const WGPURenderPassTimestampWrites* PassTimer::stamp(const char* name) {
    if (!on()) return nullptr;
    const WGPURenderPassTimestampWrites* const writes = recorded_ ? recorded_->slot.stamp() : nullptr;
    if (writes) recorded_->names[recorded_->slot.used() - 1] = name ? name : "";
    else ++unmeasured_;
    return writes;
}

void PassTimer::end_frame() {
    if (!recorded_) return;
    recorded_->slot.sent();
    recorded_ = nullptr;
}

bool PassTimer::read(std::vector<uint64_t>& ticks) {
    ticks.clear();
    Frame* const frame = recorded_;
    end_frame();
    if (!frame || unmeasured_ != 0 || !frame->slot.wait()) return false;
    ticks.assign(frame->slot.ticks().begin(), frame->slot.ticks().end());
    collect(*frame);
    return true;
}

void PassTimer::collect(Frame& frame) {
    TickSlot& slot = frame.slot;
    slot.step();
    if (!slot.ready()) return;
    const std::size_t count = keep_written(slot.ticks(), frame.last, written_ticks_, written_);
    const std::span<double> ms = std::span(passes_ms_).first(count);
    const std::span<const uint64_t> ticks = std::span(written_ticks_).first(count * 2);
    const std::optional<double> total = pass_times(ticks, {ns_per_tick_, frame.last, busy_until_}, ms);
    frame.last = std::ranges::max(slot.ticks());
    busy_until_ = std::max(busy_until_, frame.last);
    if (total || count == 0) {
        frame_ms_ = total.value_or(0);
        times_.clear();
        for (std::size_t i = 0; i < ms.size(); ++i) {
            const char* const name = frame.names[written_[i]];
            if (!times_.empty() && std::string_view(times_.back().name) == name) times_.back().ms += ms[i];
            else times_.push_back({name, ms[i]});
        }
    }
    slot.close();
}

WGPURenderPassEncoder begin_timed_pass(WGPUCommandEncoder encoder, const WGPURenderPassDescriptor& desc,
                                       PassTimer* timer, const char* name) {
    WGPURenderPassDescriptor timed = desc;
    if (const WGPURenderPassTimestampWrites* const stamp = timer ? timer->stamp(name) : nullptr)
        timed.timestampWrites = stamp;
    return wgpuCommandEncoderBeginRenderPass(encoder, &timed);
}

} // namespace render
