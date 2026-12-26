#include "load_adapter.hpp"

#include <algorithm>
#include <cstdio>

namespace renderload {
namespace {

char lower(char c) {
    return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c;
}

bool contains(std::string_view text, std::string_view needle) {
    const auto same = [](char a, char b) { return lower(a) == lower(b); };
    return std::search(text.begin(), text.end(), needle.begin(), needle.end(), same) != text.end() ||
           needle.empty();
}

const char* type_word(WGPUAdapterType type) {
    switch (type) {
    case WGPUAdapterType_DiscreteGPU:   return "discrete";
    case WGPUAdapterType_IntegratedGPU: return "integrated";
    case WGPUAdapterType_CPU:           return "software";
    default:                            return "unknown type";
    }
}

} // namespace

Pick pick_adapter(std::span<const AdapterInfo> adapters, std::string_view needle) {
    Pick pick;
    for (size_t i = 0; i < adapters.size(); ++i) {
        if (!contains(adapters[i].name, needle)) continue;
        if (pick.result == PickResult::One) return Pick{PickResult::Many, 0};
        pick = Pick{PickResult::One, i};
    }
    return pick;
}

const char* backend_word(WGPUBackendType backend) {
    switch (backend) {
    case WGPUBackendType_Vulkan: return "vulkan";
    case WGPUBackendType_D3D12:  return "dx12";
    case WGPUBackendType_Metal:  return "metal";
    default:                     return "other";
    }
}

bool backend_from_word(std::string_view word, WGPUBackendType& out) {
    for (const WGPUBackendType b :
         {WGPUBackendType_Vulkan, WGPUBackendType_D3D12, WGPUBackendType_Metal}) {
        if (word != backend_word(b)) continue;
        out = b;
        return true;
    }
    return false;
}

std::string describe(const AdapterInfo& info) {
    char ids[32];
    std::snprintf(ids, sizeof(ids), "%04x:%04x", info.vendor, info.device);
    return info.name + " | " + backend_word(info.backend) + " | " + type_word(info.type) + " | " +
           ids + " | driver " + (info.driver.empty() ? "not reported" : info.driver);
}

} // namespace renderload
