#pragma once
#include <webgpu/webgpu.h>

#include <chrono>

namespace render {

inline constexpr std::chrono::milliseconds GPU_WAIT_LIMIT{30000};

bool wait_idle(WGPUDevice device, std::chrono::milliseconds limit = GPU_WAIT_LIMIT);

} // namespace render
