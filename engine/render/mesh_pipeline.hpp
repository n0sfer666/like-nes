#pragma once
#include <webgpu/webgpu.h>

namespace render {

WGPUBindGroupLayout make_mesh_layout(WGPUDevice device);
WGPURenderPipeline make_mesh_pipeline(WGPUDevice device, WGPUTextureFormat target,
                                      WGPUBindGroupLayout texture, WGPUBindGroupLayout mesh);

} // namespace render
