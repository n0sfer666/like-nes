#include "field_pipeline.hpp"

#include <array>
#include <cstddef>

#include "field_types.hpp"
#include "field_wgsl.hpp"
#include "shape_gpu.hpp"

namespace render {
namespace {

std::array<WGPUVertexAttribute, 7> shape_attributes() {
    return {{{WGPUVertexFormat_Float32x4, offsetof(ShapeInstance, place), 0},
             {WGPUVertexFormat_Float32x4, offsetof(ShapeInstance, bounds), 1},
             {WGPUVertexFormat_Float32x4, offsetof(ShapeInstance, scale), 2},
             {WGPUVertexFormat_Uint32x4, offsetof(ShapeInstance, first), 3},
             {WGPUVertexFormat_Uint32x2, offsetof(ShapeInstance, rgba), 4},
             {WGPUVertexFormat_Float32x4, offsetof(ShapeInstance, axis), 5},
             {WGPUVertexFormat_Float32x4, offsetof(ShapeInstance, texels), 6}}};
}

} // namespace

WGPUBindGroupLayout make_field_layout(WGPUDevice device) {
    WGPUBindGroupLayoutEntry e[2] = {};
    e[0].binding = 0;
    e[0].visibility = WGPUShaderStage_Vertex;
    e[0].buffer.type = WGPUBufferBindingType_Uniform;
    e[0].buffer.minBindingSize = SCREEN_BYTES;
    e[1].binding = 1;
    e[1].visibility = WGPUShaderStage_Fragment;
    e[1].buffer.type = WGPUBufferBindingType_ReadOnlyStorage;
    e[1].buffer.minBindingSize = sizeof(FieldCell);
    WGPUBindGroupLayoutDescriptor d = {};
    d.entryCount = 2;
    d.entries = e;
    return wgpuDeviceCreateBindGroupLayout(device, &d);
}

WGPURenderPipeline make_field_pipeline(WGPUDevice device, const PassFormat& target, const ShapeStages& stages,
                                       WGPUBindGroupLayout texture, WGPUBindGroupLayout field) {
    const std::array<WGPUVertexAttribute, 7> attributes = shape_attributes();
    WGPUVertexBufferLayout shapes = {};
    shapes.arrayStride = sizeof(ShapeInstance);
    shapes.stepMode = WGPUVertexStepMode_Instance;
    shapes.attributeCount = attributes.size();
    shapes.attributes = attributes.data();
    return make_shape_pipeline(device, target, {stages, texture, field, {&shapes, 1}});
}

WGPURenderPipeline make_plain_field_pipeline(WGPUDevice device, const PassFormat& target,
                                            WGPUBindGroupLayout texture, WGPUBindGroupLayout field) {
    return make_plain_shapes(device, target,
                             {std::string(FIELD_DISTANCE_WGSL) + FIELD_SHAPE_WGSL, "field_vertex", "field_fragment",
                              texture, field, make_field_pipeline});
}

} // namespace render
