#pragma once
#include <webgpu/webgpu.h>

#include "ribbon_types.hpp"
#include "shape_pipeline.hpp"

namespace render {

WGPUBindGroupLayout make_ribbon_layout(WGPUDevice device, RibbonBuild build);
WGPURenderPipeline make_ribbon_pipeline(WGPUDevice device, const PassFormat& target, const ShapeStages& stages,
                                        WGPUBindGroupLayout texture, WGPUBindGroupLayout ribbon);
WGPURenderPipeline make_segment_pipeline(WGPUDevice device, const PassFormat& target, const ShapeStages& stages,
                                         WGPUBindGroupLayout texture, WGPUBindGroupLayout ribbon);
WGPURenderPipeline make_plain_ribbon_pipeline(WGPUDevice device, const PassFormat& target, RibbonBuild build,
                                             WGPUBindGroupLayout texture, WGPUBindGroupLayout ribbon,
                                             ShapeLayer layer = ShapeLayer::Blended);

} // namespace render
