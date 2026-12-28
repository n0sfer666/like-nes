#pragma once
#include <webgpu/webgpu.h>

namespace render {

WGPUBindGroupLayout make_field_layout(WGPUDevice device);
WGPURenderPipeline make_field_pipeline(WGPUDevice device, WGPUTextureFormat target,
                                       WGPUBindGroupLayout texture, WGPUBindGroupLayout field);

} // namespace render
