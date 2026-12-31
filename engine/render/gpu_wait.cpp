#include "gpu_wait.hpp"

#include <webgpu/wgpu.h>

#include <cstdio>
#include <thread>

namespace render {
namespace {

using Clock = std::chrono::steady_clock;

constexpr std::chrono::milliseconds SPIN{10}, PAUSE{1};

} // namespace

bool wait_idle(WGPUDevice device, std::chrono::milliseconds limit) {
    const Clock::time_point start = Clock::now();
    while (!wgpuDevicePoll(device, false, nullptr)) {
        const Clock::duration waited = Clock::now() - start;
        if (waited >= limit) {
            std::fprintf(stderr, "[gpu] the queue is still busy after %lld ms\n",
                         static_cast<long long>(limit.count()));
            return false;
        }
        if (waited < SPIN) std::this_thread::yield();
        else std::this_thread::sleep_for(PAUSE);
    }
    return true;
}

} // namespace render
