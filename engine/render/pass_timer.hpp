#pragma once
#include <webgpu/webgpu.h>

#include <array>
#include <cstdint>
#include <span>
#include <vector>

#include "tick_slot.hpp"

namespace render {

struct PassTime {
    const char* name = "";
    double ms = 0;
};

class PassTimer {
public:
    static constexpr uint32_t FRAMES = 4;
    static constexpr uint32_t PAUSE_MS = 50;

    bool init(WGPUDevice device, WGPUQueue queue, uint32_t passes, uint32_t pause_ms = PAUSE_MS);
    void shutdown();

    bool on() const { return ns_per_tick_ > 0; }
    double ns_per_tick() const { return ns_per_tick_; }

    void begin_frame();
    const WGPURenderPassTimestampWrites* stamp(const char* name = "");
    void end_frame();
    bool read(std::vector<uint64_t>& ticks);

    std::span<const PassTime> times() const { return times_; }
    double frame_ms() const { return frame_ms_; }
    uint32_t unmeasured() const { return unmeasured_; }

private:
    struct Frame {
        TickSlot slot;
        std::vector<const char*> names;
        uint64_t last = 0;
    };

    void collect(Frame& frame);

    WGPUDevice device_ = nullptr;
    std::array<Frame, FRAMES> frames_;
    Frame* recorded_ = nullptr;
    uint32_t next_ = 0;
    uint32_t unmeasured_ = 0;
    uint64_t busy_until_ = 0;
    double ns_per_tick_ = 0;
    double frame_ms_ = 0;
    std::vector<uint64_t> written_ticks_;
    std::vector<uint32_t> written_;
    std::vector<double> passes_ms_;
    std::vector<PassTime> times_;
};

WGPURenderPassEncoder begin_timed_pass(WGPUCommandEncoder encoder, const WGPURenderPassDescriptor& desc,
                                       PassTimer* timer, const char* name);

} // namespace render
