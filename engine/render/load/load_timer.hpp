#pragma once
#include <webgpu/webgpu.h>

#include <cstdint>
#include <vector>

namespace renderload {

class PassTimer {
public:
    PassTimer() = default;
    PassTimer(const PassTimer&) = delete;
    PassTimer& operator=(const PassTimer&) = delete;
    ~PassTimer() { shutdown(); }

    bool init(WGPUDevice device, WGPUQueue queue, uint32_t passes);
    void shutdown();

    void begin_frame();
    const WGPURenderPassTimestampWrites* stamp();
    bool read(std::vector<uint64_t>& ticks);

private:
    WGPUDevice device_ = nullptr;
    WGPUQueue queue_ = nullptr;
    WGPUQuerySet set_ = nullptr;
    WGPUBuffer resolved_ = nullptr;
    WGPUBuffer mapped_ = nullptr;
    std::vector<WGPURenderPassTimestampWrites> writes_;
    uint32_t used_ = 0;
    bool overflow_ = false;
};

} // namespace renderload
