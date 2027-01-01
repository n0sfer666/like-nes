#pragma once
#include <webgpu/webgpu.h>

#include <cstdint>

namespace golden_device {

WGPUDevice limited(WGPUAdapter adapter, uint32_t storage_buffers, int& uncaptured);

} // namespace golden_device
