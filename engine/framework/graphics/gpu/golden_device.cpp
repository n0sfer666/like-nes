#include "golden_device.hpp"

#include <cstdio>

extern "C" const char* __lsan_default_suppressions();
extern "C" const char* __lsan_default_suppressions() { return "leak:Device*create_bind_group_layout"; }

namespace golden_device {

WGPUDevice limited(WGPUAdapter adapter, uint32_t storage_buffers, int& uncaptured) {
    WGPUSupportedLimits have = {};
    if (!wgpuAdapterGetLimits(adapter, &have)) return nullptr;
    WGPURequiredLimits want = {};
    want.limits = have.limits;
    want.limits.maxStorageBuffersPerShaderStage = storage_buffers;
    WGPUDeviceDescriptor d = {};
    d.requiredLimits = &want;
    WGPUDevice device = nullptr;
    wgpuAdapterRequestDevice(
        adapter, &d,
        [](WGPURequestDeviceStatus, WGPUDevice made, char const*, void* to) { *static_cast<WGPUDevice*>(to) = made; },
        &device);
    if (device == nullptr) return nullptr;
    wgpuDeviceSetUncapturedErrorCallback(
        device,
        [](WGPUErrorType, char const* message, void* count) {
            std::printf("golden-device: uncaptured: %s\n", message);
            ++*static_cast<int*>(count);
        },
        &uncaptured);
    return device;
}

} // namespace golden_device
