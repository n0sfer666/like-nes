#include "load_timer.hpp"

#include <webgpu/wgpu.h>

#include <cstring>

namespace renderload {
namespace {

WGPUBuffer make_buffer(WGPUDevice device, uint64_t size, WGPUBufferUsageFlags usage) {
    WGPUBufferDescriptor bd = {};
    bd.size = size;
    bd.usage = usage;
    return wgpuDeviceCreateBuffer(device, &bd);
}

struct MapState {
    bool done = false;
    bool ok = false;
};

} // namespace

bool PassTimer::init(WGPUDevice device, WGPUQueue queue, uint32_t passes) {
    shutdown();
    if (passes == 0) return false;
    device_ = device;
    queue_ = queue;
    WGPUQuerySetDescriptor qd = {};
    qd.type = WGPUQueryType_Timestamp;
    qd.count = passes * 2;
    set_ = wgpuDeviceCreateQuerySet(device, &qd);
    const uint64_t bytes = uint64_t{passes} * 2 * sizeof(uint64_t);
    resolved_ = make_buffer(device, bytes, WGPUBufferUsage_QueryResolve | WGPUBufferUsage_CopySrc);
    mapped_ = make_buffer(device, bytes, WGPUBufferUsage_MapRead | WGPUBufferUsage_CopyDst);
    for (uint32_t i = 0; i < passes; ++i)
        writes_.push_back(WGPURenderPassTimestampWrites{set_, i * 2, i * 2 + 1});
    return set_ && resolved_ && mapped_;
}

void PassTimer::begin_frame() {
    used_ = 0;
    overflow_ = false;
}

const WGPURenderPassTimestampWrites* PassTimer::stamp() {
    if (writes_.empty()) return nullptr;
    if (used_ == writes_.size()) {
        overflow_ = true;
        return nullptr;
    }
    return &writes_[used_++];
}

bool PassTimer::read(std::vector<uint64_t>& ticks) {
    ticks.clear();
    if (writes_.empty() || used_ == 0 || overflow_) return false;
    wgpuDevicePoll(device_, true, nullptr);

    const uint32_t count = used_ * 2;
    const size_t bytes = size_t{count} * sizeof(uint64_t);
    WGPUCommandEncoder enc = wgpuDeviceCreateCommandEncoder(device_, nullptr);
    wgpuCommandEncoderResolveQuerySet(enc, set_, 0, count, resolved_, 0);
    wgpuCommandEncoderCopyBufferToBuffer(enc, resolved_, 0, mapped_, 0, bytes);
    WGPUCommandBuffer cmd = wgpuCommandEncoderFinish(enc, nullptr);
    wgpuQueueSubmit(queue_, 1, &cmd);
    wgpuCommandBufferRelease(cmd);
    wgpuCommandEncoderRelease(enc);

    MapState state;
    wgpuBufferMapAsync(
        mapped_, WGPUMapMode_Read, 0, bytes,
        [](WGPUBufferMapAsyncStatus status, void* ud) {
            auto* const s = static_cast<MapState*>(ud);
            s->ok = status == WGPUBufferMapAsyncStatus_Success;
            s->done = true;
        },
        &state);
    while (!state.done) wgpuDevicePoll(device_, true, nullptr);
    if (!state.ok) return false;
    ticks.resize(count);
    std::memcpy(ticks.data(), wgpuBufferGetConstMappedRange(mapped_, 0, bytes), bytes);
    wgpuBufferUnmap(mapped_);
    return true;
}

void PassTimer::shutdown() {
    if (mapped_) wgpuBufferRelease(mapped_);
    if (resolved_) wgpuBufferRelease(resolved_);
    if (set_) wgpuQuerySetRelease(set_);
    mapped_ = resolved_ = nullptr;
    set_ = nullptr;
    device_ = nullptr;
    queue_ = nullptr;
    writes_.clear();
    begin_frame();
}

} // namespace renderload
