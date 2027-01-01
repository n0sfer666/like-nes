#include <algorithm>
#include <array>
#include <cstdio>
#include <limits>

#include "field_batch.hpp"
#include "gpu_wait.hpp"
#include "ribbon_batch.hpp"
#include "ribbon_golden.hpp"

extern "C" const char* __lsan_default_suppressions();
extern "C" const char* __lsan_default_suppressions() { return "leak:Device*create_bind_group_layout"; }

namespace ribbon_golden {
namespace {

constexpr WGPUTextureFormat FORMAT = WGPUTextureFormat_RGBA8Unorm;

int fails = 0;
int uncaptured = 0;

void check(bool ok, const char* what) {
    if (ok) return;
    std::printf("ribbon-golden: FAIL: %s\n", what);
    ++fails;
}

WGPUDevice limited_device(WGPUAdapter adapter, uint32_t storage_buffers) {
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
        [](WGPUErrorType, char const* message, void*) {
            std::printf("ribbon-golden: uncaptured: %s\n", message);
            ++uncaptured;
        },
        nullptr);
    return device;
}

struct Tried {
    bool ready = false;
    bool on_cpu = false;
};

Tried try_ribbons(WGPUDevice device) {
    check(device != nullptr, "a device with fewer storage buffers is made");
    if (device == nullptr) return {};
    WGPUQueue queue = wgpuDeviceGetQueue(device);
    Tried tried;
    {
        render::RibbonRenderer renderer;
        tried.ready = renderer.init(device, queue, FORMAT, 4, 16);
        tried.on_cpu = renderer.built_on_cpu();
    }
    wgpuQueueSubmit(queue, 0, nullptr);
    check(render::wait_idle(device), "the device goes idle");
    wgpuQueueRelease(queue);
    return tried;
}

uint32_t past(uint64_t bytes, std::size_t each) {
    return static_cast<uint32_t>(std::min<uint64_t>(bytes / each + 1, std::numeric_limits<uint32_t>::max()));
}

void check_capacity(const GpuContext& gpu) {
    WGPUSupportedLimits have = {};
    check(wgpuDeviceGetLimits(gpu.device, &have), "the device names its limits");
    const uint64_t storage = std::min<uint64_t>(have.limits.maxStorageBufferBindingSize, have.limits.maxBufferSize);
    render::RibbonRenderer ribbons;
    const auto refused = [&](uint32_t shapes, uint32_t points, render::RibbonBuild build) {
        return !ribbons.init(gpu.device, gpu.queue, FORMAT, shapes, points, build);
    };
    const uint32_t points = past(storage, sizeof(render::RibbonPoint));
    const uint32_t segments = past(have.limits.maxBufferSize, sizeof(render::RibbonSegment));
    const uint32_t shapes = past(storage, sizeof(render::RibbonShape));
    std::printf("ribbon-golden: limits: %u points, %u segments, %u ribbons are too many\n", points, segments, shapes);
    if (uint64_t{points} * sizeof(render::RibbonPoint) > storage)
        check(refused(1, points, render::RibbonBuild::Auto), "points past the storage limit are refused");
    if (uint64_t{segments} * sizeof(render::RibbonSegment) > have.limits.maxBufferSize)
        check(refused(1, segments, render::RibbonBuild::Cpu), "segments past the buffer limit are refused");
    if (uint64_t{shapes} * sizeof(render::RibbonShape) > storage)
        check(refused(shapes, 1, render::RibbonBuild::Auto), "ribbons past the storage limit are refused");
    render::FieldRenderer fields;
    const uint32_t cells = past(storage, sizeof(render::FieldCell));
    if (uint64_t{cells} * sizeof(render::FieldCell) > storage)
        check(!fields.init(gpu.device, gpu.queue, FORMAT, 1, cells), "fields past the storage limit are refused");
}

} // namespace

int check_limits(GpuContext& gpu) {
    const std::array devices{limited_device(gpu.adapter, 2), limited_device(gpu.adapter, 1),
                             limited_device(gpu.adapter, 0)};
    const Tried two = try_ribbons(devices[0]), one = try_ribbons(devices[1]), none = try_ribbons(devices[2]);
    for (WGPUDevice device : devices)
        if (device != nullptr) wgpuDeviceRelease(device);
    std::printf("ribbon-golden: storage buffers a stage: 2 %s, 1 %s, 0 %s\n", two.on_cpu ? "cpu" : "gpu",
                one.on_cpu ? "cpu" : "gpu", none.ready ? "taken" : "refused");
    check(two.ready && !two.on_cpu, "two storage buffers build the ribbons in the shader");
    check(one.ready && one.on_cpu, "without them the ribbons move to the cpu by themselves");
    check(!none.ready, "without a storage buffer for the fragment the ribbons refuse");
    check(uncaptured == 0, "a refused layout is not an error of the game");
    check_capacity(gpu);
    return fails;
}

} // namespace ribbon_golden
