#include "load_mesh.hpp"

#include <vector>

#include "gpu_util.hpp"

namespace renderload {
namespace {

constexpr uint32_t COLUMNS = 240;
constexpr float CELL = 2.0f / static_cast<float>(COLUMNS);
constexpr float SIDE = CELL / 6.0f;

struct Vertex {
    float pos[2];
    float uv[2];
    uint32_t rgba;
};
static_assert(sizeof(Vertex) == 20);

const char* const kMeshWgsl = R"(
struct VOut { @builtin(position) pos: vec4<f32>, @location(0) color: vec4<f32> };

@vertex fn vs(@location(0) pos: vec2<f32>, @location(1) uv: vec2<f32>,
              @location(2) rgba: vec4<f32>) -> VOut {
    var o: VOut;
    o.pos = vec4<f32>(pos, 0.0, 1.0);
    o.color = rgba * vec4<f32>(uv, 1.0, 1.0);
    return o;
}

@fragment fn fs(in: VOut) -> @location(0) vec4<f32> { return in.color; }
)";

std::vector<Vertex> build_vertices() {
    std::vector<Vertex> out;
    out.reserve(Mesh::VERTICES);
    for (uint32_t i = 0; i < Mesh::VERTICES / 3; ++i) {
        const float x = static_cast<float>(i % COLUMNS) * CELL - 1.0f;
        const float y = static_cast<float>(i / COLUMNS) * CELL - 1.0f;
        const uint32_t rgba = 0xff000000u | (i * 2654435761u >> 8);
        out.push_back(Vertex{{x, y}, {0, 0}, rgba});
        out.push_back(Vertex{{x + SIDE, y}, {1, 0}, rgba});
        out.push_back(Vertex{{x, y + SIDE}, {0, 1}, rgba});
    }
    return out;
}

} // namespace

bool Mesh::init(const GpuContext& gpu, WGPUTextureFormat target) {
    const std::vector<Vertex> data = build_vertices();
    vertices_ = make_filled_buffer(gpu, WGPUBufferUsage_Vertex, data.data(),
                                   data.size() * sizeof(Vertex));
    const Own<WGPUShaderModuleImpl> shader(make_shader(gpu.device, kMeshWgsl));

    WGPUVertexAttribute a[3] = {};
    a[0].format = WGPUVertexFormat_Float32x2;
    a[0].offset = offsetof(Vertex, pos);
    a[1].format = WGPUVertexFormat_Float32x2;
    a[1].offset = offsetof(Vertex, uv);
    a[1].shaderLocation = 1;
    a[2].format = WGPUVertexFormat_Unorm8x4;
    a[2].offset = offsetof(Vertex, rgba);
    a[2].shaderLocation = 2;
    WGPUVertexBufferLayout vbl = {};
    vbl.arrayStride = sizeof(Vertex);
    vbl.stepMode = WGPUVertexStepMode_Vertex;
    vbl.attributeCount = 3;
    vbl.attributes = a;

    WGPUColorTargetState ct = {};
    ct.format = target;
    ct.writeMask = WGPUColorWriteMask_All;
    WGPUFragmentState fs = {};
    fs.module = shader.get();
    fs.entryPoint = "fs";
    fs.targetCount = 1;
    fs.targets = &ct;
    WGPURenderPipelineDescriptor rp = {};
    rp.vertex.module = shader.get();
    rp.vertex.entryPoint = "vs";
    rp.vertex.bufferCount = 1;
    rp.vertex.buffers = &vbl;
    rp.primitive.topology = WGPUPrimitiveTopology_TriangleList;
    rp.primitive.cullMode = WGPUCullMode_None;
    rp.multisample.count = 1;
    rp.multisample.mask = 0xFFFFFFFF;
    rp.fragment = &fs;
    pipeline_.reset(wgpuDeviceCreateRenderPipeline(gpu.device, &rp));
    return vertices_ && pipeline_;
}

void Mesh::draw(WGPURenderPassEncoder pass, uint32_t copies) const {
    wgpuRenderPassEncoderSetPipeline(pass, pipeline_.get());
    wgpuRenderPassEncoderSetVertexBuffer(pass, 0, vertices_.get(), 0,
                                         uint64_t{VERTICES} * sizeof(Vertex));
    wgpuRenderPassEncoderDraw(pass, VERTICES, copies, 0, 0);
}

} // namespace renderload
