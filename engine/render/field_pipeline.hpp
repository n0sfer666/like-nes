#pragma once
#include <webgpu/webgpu.h>

#include "shape_pipeline.hpp"

namespace render {

WGPUBindGroupLayout make_field_layout(WGPUDevice device);
WGPURenderPipeline make_field_pipeline(WGPUDevice device, const PassFormat& target, const ShapeStages& stages,
                                       WGPUBindGroupLayout texture, WGPUBindGroupLayout field);
WGPURenderPipeline make_plain_field_pipeline(WGPUDevice device, const PassFormat& target,
                                           WGPUBindGroupLayout texture, WGPUBindGroupLayout field);

} // namespace render
