#pragma once
#include <webgpu/webgpu.h>

#include "shape_pipeline.hpp"

namespace render {

WGPUBindGroupLayout make_mesh_layout(WGPUDevice device);
WGPURenderPipeline make_mesh_pipeline(WGPUDevice device, WGPUTextureFormat target, const ShapeStages& stages,
                                      WGPUBindGroupLayout texture, WGPUBindGroupLayout mesh);
WGPURenderPipeline make_plain_mesh_pipeline(WGPUDevice device, WGPUTextureFormat target,
                                           WGPUBindGroupLayout texture, WGPUBindGroupLayout mesh);

} // namespace render
