#include "gpu_wait_fake.hpp"

#include <webgpu/wgpu.h>

namespace gpu_wait_fake {

Queue& queue() {
    static Queue state;
    return state;
}

} // namespace gpu_wait_fake

WGPUBool wgpuDevicePoll(WGPUDevice, WGPUBool wait, WGPUWrappedSubmissionIndex const*) {
    gpu_wait_fake::Queue& queue = gpu_wait_fake::queue();
    ++queue.polls;
    if (wait) ++queue.blocking;
    return wait || queue.polls > queue.busy_polls;
}
