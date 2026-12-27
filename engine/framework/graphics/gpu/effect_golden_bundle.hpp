#pragma once
#include <string>

#include <webgpu/webgpu.h>

struct GpuContext;

namespace effect_golden {

void bundle_target(GpuContext& gpu, const std::string& dir, WGPUTextureFormat format, const char* name);

} // namespace effect_golden
