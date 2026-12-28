#pragma once
#include <webgpu/webgpu.h>

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace renderload {

struct AdapterInfo {
    std::string name;
    std::string driver;
    WGPUBackendType backend = WGPUBackendType_Undefined;
    WGPUAdapterType type = WGPUAdapterType_Unknown;
    uint32_t vendor = 0;
    uint32_t device = 0;
};

enum class PickResult { One, None, Many };

struct Pick {
    PickResult result = PickResult::None;
    size_t index = 0;
};

Pick pick_adapter(std::span<const AdapterInfo> adapters, std::string_view needle);

const char* backend_word(WGPUBackendType backend);
bool backend_from_word(std::string_view word, WGPUBackendType& out);
std::string describe(const AdapterInfo& info);

} // namespace renderload
