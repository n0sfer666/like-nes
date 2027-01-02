#include "ribbon_pipeline.hpp"

#include <cstddef>
#include <iterator>
#include <string>

#include "ribbon_cover_wgsl.hpp"
#include "ribbon_dash_wgsl.hpp"
#include "ribbon_segment_wgsl.hpp"
#include "ribbon_segments.hpp"
#include "ribbon_texture_wgsl.hpp"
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

const char* fragment_of(ShapeLayer layer) {
    switch (layer) {
        case ShapeLayer::Once: return "ribbon_once_fragment";
        case ShapeLayer::Erase: return "ribbon_erase_fragment";
        default: return "ribbon_fragment";
    }
}

} // namespace

WGPUBindGroupLayout make_ribbon_layout(WGPUDevice device, RibbonBuild build) {
    const bool cpu = build == RibbonBuild::Cpu;
    const WGPUShaderStageFlags shape_stages = WGPUShaderStage_Fragment | (cpu ? 0 : WGPUShaderStage_Vertex);
    const WGPUBindGroupLayoutEntry entries[] = {
        entry(0, WGPUShaderStage_Vertex, WGPUBufferBindingType_Uniform, SCREEN_BYTES),
        entry(2, shape_stages, WGPUBufferBindingType_ReadOnlyStorage, sizeof(RibbonShape)),
        entry(1, WGPUShaderStage_Vertex, WGPUBufferBindingType_ReadOnlyStorage, sizeof(RibbonPoint))};
    WGPUBindGroupLayoutDescriptor d = {};
    d.entryCount = std::size(entries) - (cpu ? 1 : 0);
    d.entries = entries;
    return wgpuDeviceCreateBindGroupLayout(device, &d);
}

WGPURenderPipeline make_ribbon_pipeline(WGPUDevice device, const PassFormat& target, const ShapeStages& stages,
                                        WGPUBindGroupLayout texture, WGPUBindGroupLayout ribbon) {
    return make_shape_pipeline(device, target, {stages, texture, ribbon, {}, false});
}

WGPURenderPipeline make_segment_pipeline(WGPUDevice device, const PassFormat& target, const ShapeStages& stages,
                                         WGPUBindGroupLayout texture, WGPUBindGroupLayout ribbon) {
    const WGPUVertexAttribute attributes[] = {
        {WGPUVertexFormat_Float32x4, offsetof(RibbonSegment, corners), 0},
        {WGPUVertexFormat_Float32x4, offsetof(RibbonSegment, corners) + 2 * sizeof(Point), 1},
        {WGPUVertexFormat_Float32x4, offsetof(RibbonSegment, at_prev), 2},
        {WGPUVertexFormat_Float32x4, offsetof(RibbonSegment, at_next), 3},
        {WGPUVertexFormat_Float32x4, offsetof(RibbonSegment, dir_prev), 4},
        {WGPUVertexFormat_Float32x2, offsetof(RibbonSegment, dir_next), 5},
        {WGPUVertexFormat_Float32x4, offsetof(RibbonSegment, prev), 6},
        {WGPUVertexFormat_Float32x4, offsetof(RibbonSegment, own), 7},
        {WGPUVertexFormat_Float32x4, offsetof(RibbonSegment, next), 8},
        {WGPUVertexFormat_Float32x3, offsetof(RibbonSegment, inner), 9},
        {WGPUVertexFormat_Uint32x2, offsetof(RibbonSegment, ribbon), 10}};
    WGPUVertexBufferLayout segments = {};
    segments.arrayStride = sizeof(RibbonSegment);
    segments.stepMode = WGPUVertexStepMode_Instance;
    segments.attributeCount = std::size(attributes);
    segments.attributes = attributes;
    return make_shape_pipeline(device, target, {stages, texture, ribbon, {&segments, 1}, false});
}

WGPURenderPipeline make_plain_ribbon_pipeline(WGPUDevice device, const PassFormat& target, RibbonBuild build,
                                             WGPUBindGroupLayout texture, WGPUBindGroupLayout ribbon,
                                             ShapeLayer layer) {
    const bool cpu = build == RibbonBuild::Cpu;
    const std::string vertex = cpu ? RIBBON_SEGMENT_WGSL : std::string(RIBBON_PLACE_WGSL) + RIBBON_VERTEX_WGSL;
    return make_plain_shapes(
        device, target,
        {std::string(RIBBON_SHAPE_WGSL) + RIBBON_OUT_WGSL + vertex + RIBBON_COVER_WGSL + RIBBON_WAY_WGSL +
             RIBBON_DASH_WGSL + RIBBON_TEXTURE_WGSL + RIBBON_SPOT_WGSL + RIBBON_FRAGMENT_WGSL,
         cpu ? "ribbon_segment_vertex" : "ribbon_vertex", fragment_of(layer), texture, ribbon,
         cpu ? make_segment_pipeline : make_ribbon_pipeline, layer});
}

} // namespace render
