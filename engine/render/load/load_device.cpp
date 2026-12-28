#include "load_device.hpp"

#include <webgpu/wgpu.h>

#include <cstdio>

namespace renderload {
namespace {

std::vector<WGPUAdapter> enumerate(const GpuContext& gpu) {
    WGPUInstanceEnumerateAdapterOptions primary = {};
    primary.backends = WGPUInstanceBackend_Primary;
    const auto* const options = gpu.backend == WGPUBackendType_Undefined ? &primary : nullptr;
    std::vector<WGPUAdapter> found(wgpuInstanceEnumerateAdapters(gpu.instance, options, nullptr));
    if (!found.empty()) found.resize(wgpuInstanceEnumerateAdapters(gpu.instance, options, found.data()));
    return found;
}

AdapterInfo info_of(WGPUAdapter adapter) {
    WGPUAdapterProperties p = {};
    wgpuAdapterGetProperties(adapter, &p);
    AdapterInfo info;
    info.name = p.name ? p.name : "";
    info.driver = p.driverDescription ? p.driverDescription : "";
    info.backend = p.backendType;
    info.type = p.adapterType;
    info.vendor = p.vendorID;
    info.device = p.deviceID;
    return info;
}

WGPUDevice request_device(Device& out) {
    WGPUDevice device = nullptr;
    const WGPUFeatureName timestamp = WGPUFeatureName_TimestampQuery;
    WGPUDeviceDescriptor desc = {};
    desc.label = "like-nes-load-device";
    desc.requiredFeatureCount = out.timestamps ? 1 : 0;
    desc.requiredFeatures = &timestamp;
    desc.deviceLostCallback = [](WGPUDeviceLostReason reason, char const* msg, void* ud) {
        std::fprintf(stderr, "[load] device lost (reason %u): %s\n", static_cast<unsigned>(reason),
                     msg ? msg : "?");
        static_cast<std::atomic<bool>*>(ud)->store(true);
    };
    desc.deviceLostUserdata = &out.gpu.device_lost;
    wgpuAdapterRequestDevice(
        out.gpu.adapter, &desc,
        [](WGPURequestDeviceStatus status, WGPUDevice d, char const* msg, void* ud) {
            if (status != WGPURequestDeviceStatus_Success)
                std::fprintf(stderr, "[load] device request failed: %s\n", msg ? msg : "?");
            *static_cast<WGPUDevice*>(ud) = d;
        },
        &device);
    return device;
}

void refuse(PickResult result, const std::string& needle, const std::vector<AdapterInfo>& infos) {
    std::fprintf(stderr, "[load] %s adapter matches \"%s\"; name one with --adapter%s\n",
                 result == PickResult::Many ? "more than one" : "no", needle.c_str(),
                 result == PickResult::Many ? " and, if needed, --backend" : "");
    for (const AdapterInfo& info : infos)
        std::fprintf(stderr, "[load]   %s\n", describe(info).c_str());
    if (infos.empty()) std::fprintf(stderr, "[load]   this machine reports no adapters\n");
}

bool presents_to(WGPUSurface surface, WGPUAdapter adapter) {
    WGPUSurfaceCapabilities caps = {};
    wgpuSurfaceGetCapabilities(surface, adapter, &caps);
    const bool ok = caps.formatCount != 0;
    wgpuSurfaceCapabilitiesFreeMembers(caps);
    return ok;
}

} // namespace

std::vector<AdapterInfo> list_adapters(const GpuContext& gpu) {
    std::vector<AdapterInfo> infos;
    for (WGPUAdapter adapter : enumerate(gpu)) {
        infos.push_back(info_of(adapter));
        wgpuAdapterRelease(adapter);
    }
    return infos;
}

bool open_device(Device& out, const std::string& adapter, WGPUSurface surface) {
    GpuContext& gpu = out.gpu;
    if (!gpu.instance) gpu.instance = gpu.create_instance();
    if (!gpu.instance) return false;

    const std::vector<WGPUAdapter> adapters = enumerate(gpu);
    std::vector<AdapterInfo> infos;
    for (WGPUAdapter a : adapters) infos.push_back(info_of(a));
    const Pick pick = pick_adapter(infos, adapter);
    for (size_t i = 0; i < adapters.size(); ++i) {
        if (pick.result == PickResult::One && i == pick.index) gpu.adapter = adapters[i];
        else wgpuAdapterRelease(adapters[i]);
    }
    if (pick.result != PickResult::One) {
        refuse(pick.result, adapter, infos);
        return false;
    }
    out.info = infos[pick.index];
    if (surface && !presents_to(surface, gpu.adapter)) {
        std::fprintf(stderr, "[load] this adapter cannot present to the window: %s\n",
                     describe(out.info).c_str());
        return false;
    }
    out.timestamps = wgpuAdapterHasFeature(gpu.adapter, WGPUFeatureName_TimestampQuery);
    gpu.device_lost.store(false);
    gpu.device = request_device(out);
    if (!gpu.device) return false;
    wgpuDeviceSetUncapturedErrorCallback(
        gpu.device,
        [](WGPUErrorType type, char const* msg, void* ud) {
            std::fprintf(stderr, "[load] gpu error %u: %s\n", static_cast<unsigned>(type),
                         msg ? msg : "?");
            static_cast<std::atomic<uint32_t>*>(ud)->fetch_add(1);
        },
        &out.errors);
    gpu.queue = wgpuDeviceGetQueue(gpu.device);
    return gpu.queue != nullptr;
}

} // namespace renderload
