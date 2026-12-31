#include "mesh_pipeline.hpp"

#include <cstddef>
#include <iterator>

#include "mesh_types.hpp"
#include "mesh_wgsl.hpp"
#include "shape_gpu.hpp"

namespace render {

WGPUBindGroupLayout make_mesh_layout(WGPUDevice device) {
    WGPUBindGroupLayoutEntry e = {};
    e.binding = 0;
    e.visibility = WGPUShaderStage_Vertex;
    e.buffer.type = WGPUBufferBindingType_Uniform;
    e.buffer.minBindingSize = SCREEN_BYTES;
    WGPUBindGroupLayoutDescriptor d = {};
    d.entryCount = 1;
    d.entries = &e;
    return wgpuDeviceCreateBindGroupLayout(device, &d);
}

WGPURenderPipeline make_mesh_pipeline(WGPUDevice device, const PassFormat& target, const ShapeStages& stages,
                                      WGPUBindGroupLayout texture, WGPUBindGroupLayout mesh) {
    const WGPUVertexAttribute corner[] = {{WGPUVertexFormat_Float32x2, offsetof(MeshVertex, x), 0},
                                          {WGPUVertexFormat_Float32x2, offsetof(MeshVertex, depth), 1},
                                          {WGPUVertexFormat_Sint16x2, offsetof(MeshVertex, out_x), 2}};
    const WGPUVertexAttribute copy[] = {{WGPUVertexFormat_Float32x4, offsetof(MeshInstance, place), 3},
                                        {WGPUVertexFormat_Float32x4, offsetof(MeshInstance, axis), 4},
                                        {WGPUVertexFormat_Float32x4, offsetof(MeshInstance, texels), 5},
                                        {WGPUVertexFormat_Uint32x2, offsetof(MeshInstance, rgba), 6},
                                        {WGPUVertexFormat_Float32, offsetof(MeshInstance, scale), 7},
                                        {WGPUVertexFormat_Uint32, offsetof(MeshInstance, flags), 8},
                                        {WGPUVertexFormat_Float32, offsetof(MeshInstance, z), 12}};
    WGPUVertexBufferLayout buffers[2] = {};
    buffers[0].arrayStride = sizeof(MeshVertex);
    buffers[0].stepMode = WGPUVertexStepMode_Vertex;
    buffers[0].attributeCount = std::size(corner);
    buffers[0].attributes = corner;
    buffers[1].arrayStride = sizeof(MeshInstance);
    buffers[1].stepMode = WGPUVertexStepMode_Instance;
    buffers[1].attributeCount = std::size(copy);
    buffers[1].attributes = copy;
    return make_shape_pipeline(device, target, {stages, texture, mesh, buffers});
}

WGPURenderPipeline make_plain_mesh_pipeline(WGPUDevice device, const PassFormat& target,
                                           WGPUBindGroupLayout texture, WGPUBindGroupLayout mesh) {
    return make_plain_shapes(device, target,
                             {MESH_WGSL, "mesh_vertex", "mesh_fragment", texture, mesh, make_mesh_pipeline});
}

WGPURenderPipeline make_middle_pipeline(WGPUDevice device, const PassFormat& target, WGPUBindGroupLayout texture,
                                        WGPUBindGroupLayout mesh) {
    return make_plain_shapes(device, target,
                             {MESH_WGSL, "mesh_vertex", "mesh_fragment", texture, mesh, make_mesh_pipeline,
                              ShapeLayer::Middle});
}

} // namespace render
