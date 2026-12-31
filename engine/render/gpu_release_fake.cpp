#include "gpu_release_fake.hpp"

#include <webgpu/wgpu.h>

#include <array>
#include <utility>

#include "gpu_wait.hpp"

namespace gpu_release_fake {

Calls& calls() {
    static Calls state;
    return state;
}

void finish_work() {
    std::exchange(calls().work_done, nullptr)(WGPUQueueWorkDoneStatus_Success, calls().work_done_data);
}

void finish_map(WGPUBufferMapAsyncStatus status) {
    std::exchange(calls().mapped, nullptr)(status, calls().mapped_data);
}

} // namespace gpu_release_fake

namespace {

using gpu_release_fake::calls;

constexpr std::array<uint64_t, 8> TICKS{7, 9};
int object = 0;

void* handle() { return &object; }

} // namespace

bool render::wait_idle(WGPUDevice, std::chrono::milliseconds) {
    ++calls().waits;
    if (!calls().idle) return false;
    if (calls().work_done) gpu_release_fake::finish_work();
    if (calls().mapped) gpu_release_fake::finish_map();
    return true;
}

WGPUInstance wgpuCreateInstance(WGPUInstanceDescriptor const*) { return static_cast<WGPUInstance>(handle()); }
void wgpuInstanceRequestAdapter(WGPUInstance, WGPURequestAdapterOptions const*, WGPURequestAdapterCallback done, void* data) {
    done(WGPURequestAdapterStatus_Success, static_cast<WGPUAdapter>(handle()), nullptr, data);
}
void wgpuAdapterRequestDevice(WGPUAdapter, WGPUDeviceDescriptor const*, WGPURequestDeviceCallback done, void* data) {
    done(WGPURequestDeviceStatus_Success, static_cast<WGPUDevice>(handle()), nullptr, data);
}
WGPUBool wgpuAdapterHasFeature(WGPUAdapter, WGPUFeatureName) { return true; }
WGPUBool wgpuDeviceHasFeature(WGPUDevice, WGPUFeatureName) { return true; }
void wgpuAdapterGetProperties(WGPUAdapter, WGPUAdapterProperties*) {}
void wgpuDeviceSetUncapturedErrorCallback(WGPUDevice, WGPUErrorCallback, void*) {}
WGPUQueue wgpuDeviceGetQueue(WGPUDevice) { return static_cast<WGPUQueue>(handle()); }

void wgpuQueueRelease(WGPUQueue) { ++calls().context_releases; }
void wgpuDeviceRelease(WGPUDevice) { ++calls().context_releases; }
void wgpuAdapterRelease(WGPUAdapter) { ++calls().context_releases; }
void wgpuInstanceRelease(WGPUInstance) { ++calls().context_releases; }

WGPUQuerySet wgpuDeviceCreateQuerySet(WGPUDevice, WGPUQuerySetDescriptor const*) {
    return static_cast<WGPUQuerySet>(handle());
}
WGPUBuffer wgpuDeviceCreateBuffer(WGPUDevice, WGPUBufferDescriptor const*) { return static_cast<WGPUBuffer>(handle()); }
WGPUCommandEncoder wgpuDeviceCreateCommandEncoder(WGPUDevice, WGPUCommandEncoderDescriptor const*) {
    return static_cast<WGPUCommandEncoder>(handle());
}
void wgpuCommandEncoderResolveQuerySet(WGPUCommandEncoder, WGPUQuerySet, uint32_t, uint32_t, WGPUBuffer, uint64_t) {}
void wgpuCommandEncoderCopyBufferToBuffer(WGPUCommandEncoder, WGPUBuffer, uint64_t, WGPUBuffer, uint64_t, uint64_t) {}
WGPUCommandBuffer wgpuCommandEncoderFinish(WGPUCommandEncoder, WGPUCommandBufferDescriptor const*) {
    return static_cast<WGPUCommandBuffer>(handle());
}
void wgpuCommandEncoderRelease(WGPUCommandEncoder) {}
void wgpuCommandBufferRelease(WGPUCommandBuffer) {}
void wgpuQueueSubmit(WGPUQueue, size_t, WGPUCommandBuffer const*) {}
void wgpuQueueOnSubmittedWorkDone(WGPUQueue, WGPUQueueWorkDoneCallback done, void* data) {
    calls().work_done = done;
    calls().work_done_data = data;
}
void wgpuBufferMapAsync(WGPUBuffer, WGPUMapModeFlags, size_t, size_t, WGPUBufferMapCallback done, void* data) {
    calls().mapped = done;
    calls().mapped_data = data;
}
void const* wgpuBufferGetConstMappedRange(WGPUBuffer, size_t, size_t) { return TICKS.data(); }
void wgpuBufferUnmap(WGPUBuffer) {}
void wgpuBufferRelease(WGPUBuffer) {
    ++calls().slot_releases;
    if (calls().mapped) gpu_release_fake::finish_map(WGPUBufferMapAsyncStatus_UnmappedBeforeCallback);
}
void wgpuQuerySetRelease(WGPUQuerySet) { ++calls().slot_releases; }
