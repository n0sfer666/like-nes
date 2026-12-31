#pragma once
#include <webgpu/webgpu.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <span>

#include "draw_list.hpp"

namespace render {

inline constexpr uint64_t SCREEN_BYTES = 16;

inline WGPUBuffer make_buffer(WGPUDevice device, WGPUBufferUsageFlags usage, uint64_t size) {
    WGPUBufferDescriptor d = {};
    d.usage = usage | WGPUBufferUsage_CopyDst;
    d.size = size;
    return wgpuDeviceCreateBuffer(device, &d);
}

inline bool vertices_fit(WGPUDevice device, uint64_t bytes) {
    WGPUSupportedLimits limits = {};
    return wgpuDeviceGetLimits(device, &limits) && bytes <= limits.limits.maxBufferSize;
}

inline bool storage_fits(WGPUDevice device, uint64_t bytes) {
    WGPUSupportedLimits limits = {};
    return wgpuDeviceGetLimits(device, &limits) && bytes <= limits.limits.maxBufferSize &&
           bytes <= limits.limits.maxStorageBufferBindingSize;
}

inline WGPUBindGroup make_group(WGPUDevice device, WGPUBindGroupLayout layout,
                                std::span<const WGPUBindGroupEntry> entries) {
    WGPUBindGroupDescriptor d = {};
    d.layout = layout;
    d.entryCount = entries.size();
    d.entries = entries.data();
    return wgpuDeviceCreateBindGroup(device, &d);
}

inline WGPUBindGroupEntry buffer_entry(uint32_t binding, WGPUBuffer buffer, uint64_t size) {
    WGPUBindGroupEntry e = {};
    e.binding = binding;
    e.buffer = buffer;
    e.size = size;
    return e;
}

template <typename Instance>
bool in_draw_order(const DrawList& draws, DrawKind kind, std::span<const Instance> from,
                   std::span<Instance> to, uint32_t& taken) {
    taken = 0;
    for (uint32_t i = 0; i < draws.count(); ++i) {
        const DrawItem& item = draws.drawn(i);
        if (item.kind != kind) continue;
        const QuadRun& r = item.range;
        if (r.first > from.size() || r.count > from.size() - r.first || r.count > to.size() - taken) return false;
        std::copy_n(from.data() + r.first, r.count, to.data() + taken);
        taken += r.count;
    }
    return true;
}

} // namespace render
