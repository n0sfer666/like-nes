#pragma once
#include <webgpu/webgpu.h>

#include <cstdint>
#include <optional>

#include "tick_slot.hpp"

namespace render {

std::optional<double> ns_per_tick(WGPUDevice device, WGPUQueue queue, TickSlot& slot, uint32_t pause_ms);

} // namespace render
