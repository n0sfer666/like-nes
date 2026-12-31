#pragma once
#include <webgpu/webgpu.h>

#include "shape_pipeline.hpp"

namespace render {

WGPUBindGroupLayout make_ribbon_layout(WGPUDevice device);
WGPURenderPipeline make_ribbon_pipeline(WGPUDevice device, const PassFormat& target, const ShapeStages& stages,
                                        WGPUBindGroupLayout texture, WGPUBindGroupLayout ribbon);
WGPURenderPipeline make_plain_ribbon_pipeline(WGPUDevice device, const PassFormat& target,
                                             WGPUBindGroupLayout texture, WGPUBindGroupLayout ribbon);

} // namespace render
