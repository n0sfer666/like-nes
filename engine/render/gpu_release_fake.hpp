#pragma once
#include <webgpu/webgpu.h>

#include <cstdint>

namespace gpu_release_fake {

struct Calls {
    bool idle = true;
    uint32_t waits = 0;
    uint32_t context_releases = 0;
    uint32_t slot_releases = 0;
    WGPUQueueWorkDoneCallback work_done = nullptr;
    void* work_done_data = nullptr;
    WGPUBufferMapCallback mapped = nullptr;
    void* mapped_data = nullptr;
};

Calls& calls();
void finish_work();
void finish_map(WGPUBufferMapAsyncStatus status = WGPUBufferMapAsyncStatus_Success);

} // namespace gpu_release_fake
