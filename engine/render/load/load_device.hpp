#pragma once
#include <atomic>
#include <cstdint>
#include <string>
#include <vector>

#include "gpu.hpp"
#include "load_adapter.hpp"

namespace renderload {

struct Device {
    GpuContext gpu;
    AdapterInfo info;
    bool timestamps = false;
    std::atomic<uint32_t> errors{0};
};

std::vector<AdapterInfo> list_adapters(const GpuContext& gpu);
bool open_device(Device& out, const std::string& adapter, WGPUSurface surface);

} // namespace renderload
