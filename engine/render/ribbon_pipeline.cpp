#include "ribbon_pipeline.hpp"

#include <iterator>
#include <string>

#include "ribbon_cover_wgsl.hpp"
#include "ribbon_types.hpp"
#include "ribbon_wgsl.hpp"
#include "shape_gpu.hpp"

namespace render {
namespace {

WGPUBindGroupLayoutEntry entry(uint32_t binding, WGPUShaderStageFlags stages, WGPUBufferBindingType type,
                               uint64_t size) {
    WGPUBindGroupLayoutEntry e = {};
    e.binding = binding;
    e.visibility = stages;
    e.buffer.type = type;
    e.buffer.minBindingSize = size;
    return e;
}

} // namespace

WGPUBindGroupLayout make_ribbon_layout(WGPUDevice device) {
    const WGPUBindGroupLayoutEntry entries[] = {
        entry(0, WGPUShaderStage_Vertex, WGPUBufferBindingType_Uniform, SCREEN_BYTES),
        entry(1, WGPUShaderStage_Vertex, WGPUBufferBindingType_ReadOnlyStorage, sizeof(RibbonPoint)),
        entry(2, WGPUShaderStage_Vertex | WGPUShaderStage_Fragment, WGPUBufferBindingType_ReadOnlyStorage,
              sizeof(RibbonShape))};
    WGPUBindGroupLayoutDescriptor d = {};
    d.entryCount = std::size(entries);
    d.entries = entries;
    return wgpuDeviceCreateBindGroupLayout(device, &d);
}

WGPURenderPipeline make_ribbon_pipeline(WGPUDevice device, const PassFormat& target, const ShapeStages& stages,
                                        WGPUBindGroupLayout texture, WGPUBindGroupLayout ribbon) {
    return make_shape_pipeline(device, target, {stages, texture, ribbon, {}});
}

WGPURenderPipeline make_plain_ribbon_pipeline(WGPUDevice device, const PassFormat& target,
                                             WGPUBindGroupLayout texture, WGPUBindGroupLayout ribbon) {
    return make_plain_shapes(device, target,
                             {std::string(RIBBON_SHAPE_WGSL) + RIBBON_PLACE_WGSL + RIBBON_VERTEX_WGSL +
                                  RIBBON_COVER_WGSL + RIBBON_FRAGMENT_WGSL,
                              "ribbon_vertex", "ribbon_fragment", texture, ribbon, make_ribbon_pipeline});
}

} // namespace render
