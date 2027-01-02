#pragma once
#include <webgpu/webgpu.h>

#include "ribbon_pipeline.hpp"
#include "wgpu_error.hpp"

namespace render {

inline WGPUBindGroupLayout accepted_ribbon_layout(WGPUDevice device, RibbonBuild build) {
    mat::detail::error_scope_begin(device);
    WGPUBindGroupLayout layout = make_ribbon_layout(device, build);
    if (mat::detail::error_scope_end(device).empty()) return layout;
    if (layout) wgpuBindGroupLayoutRelease(layout);
    return nullptr;
}

} // namespace render
