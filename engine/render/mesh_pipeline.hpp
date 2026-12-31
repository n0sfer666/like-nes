#pragma once
#include <webgpu/webgpu.h>

#include "shape_pipeline.hpp"

namespace render {

WGPUBindGroupLayout make_mesh_layout(WGPUDevice device);
WGPURenderPipeline make_mesh_pipeline(WGPUDevice device, const PassFormat& target, const ShapeStages& stages,
                                      WGPUBindGroupLayout texture, WGPUBindGroupLayout mesh);
WGPURenderPipeline make_plain_mesh_pipeline(WGPUDevice device, const PassFormat& target,
                                           WGPUBindGroupLayout texture, WGPUBindGroupLayout mesh);

WGPURenderPipeline make_middle_pipeline(WGPUDevice device, const PassFormat& target, WGPUBindGroupLayout texture,
                                        WGPUBindGroupLayout mesh);

} // namespace render
