#include "quad_batch.hpp"

#include <cstdio>
#include <string>
#include <utility>

#include "material_bundle.hpp"
#include "material_set.hpp"
#include "material_source.hpp"
#include "quad_gpu.hpp"
#include "quad_materials.hpp"
#include "quad_pipeline.hpp"
#include "quad_trims.hpp"

namespace render {
namespace {

enum class Bound { Nothing, Whole, Trimmed, Material };

WGPUBuffer make_buffer(WGPUDevice device, WGPUBufferUsageFlags usage, uint64_t size) {
    WGPUBufferDescriptor bd = {};
    bd.usage = usage | WGPUBufferUsage_CopyDst;
    bd.size = size;
    return wgpuDeviceCreateBuffer(device, &bd);
}

} // namespace

QuadRenderer::QuadRenderer() = default;

QuadRenderer::~QuadRenderer() { shutdown(); }

bool QuadRenderer::init(WGPUDevice device, WGPUQueue queue, const PassFormat& target,
                        uint32_t capacity, RibbonBuild ribbons) {
    shutdown();
    if (device == nullptr || queue == nullptr || capacity == 0) return false;
    device_ = device;
    queue_ = queue;
    capacity_ = capacity;
    target_ = target;
    ribbons_ = ribbons;
    texel_ = quad_texel_format(target.color);
    layout_ = make_quad_layout(device);
    pipeline_ = make_quad_pipeline(device, target, layout_);
    instances_ = make_buffer(device, WGPUBufferUsage_Vertex, uint64_t{capacity} * sizeof(Quad));
    screen_ = make_buffer(device, WGPUBufferUsage_Uniform, 16);
    return layout_ && pipeline_ && instances_ && screen_;
}

bool QuadRenderer::add_texture(const uint8_t* rgba, uint32_t w, uint32_t h) {
    if (layout_ == nullptr || screen_ == nullptr || rgba == nullptr || w == 0 || h == 0)
        return false;
    Texture t;
    t.texture = make_rgba8_texture(device_, queue_, texel_, rgba, w, h);
    if (t.texture == nullptr) return false;
    t.view = wgpuTextureCreateView(t.texture, nullptr);
    WGPUBindGroupEntry b[2] = {};
    b[0].binding = 0; b[0].buffer = screen_; b[0].size = 16;
    b[1].binding = 1; b[1].textureView = t.view;
    WGPUBindGroupDescriptor bgd = {};
    bgd.layout = layout_; bgd.entryCount = 2; bgd.entries = b;
    t.group = wgpuDeviceCreateBindGroup(device_, &bgd);
    if (t.group == nullptr) {
        if (t.view) wgpuTextureViewRelease(t.view);
        wgpuTextureRelease(t.texture);
        return false;
    }
    textures_.push_back(t);
    return true;
}

bool QuadRenderer::load_trims(std::span<const QuadTrim> trims) {
    trims_.reset();
    uploaded_ = 0;
    if (device_ == nullptr || trims.empty() || trims.size() > UINT16_MAX) return false;
    auto loaded = std::make_unique<QuadTrims>();
    if (!loaded->init(device_, queue_, target_, layout_, capacity_, trims)) return false;
    trims_ = std::move(loaded);
    return true;
}

bool QuadRenderer::add_materials(const MaterialSource& source, MaterialSet& out) {
    out = MaterialSet{};
    if (device_ == nullptr) return false;
    if (!materials_) {
        auto materials = std::make_unique<QuadMaterials>();
        if (!materials->init(device_, queue_, target_, capacity_, ribbons_)) return false;
        materials_ = std::move(materials);
    }
    return materials_->add(source, out);
}

bool QuadRenderer::add_materials(const asset::BundleView& own, MaterialSet& out,
                                 const asset::BundleView* library) {
    out = MaterialSet{};
    BundleMaterials read;
    std::string error;
    if (!read_materials(own, library, read, error)) {
        std::fprintf(stderr, "[material] %s\n", error.c_str());
        return false;
    }
    return add_materials(MaterialSource{&read.table, read.wgsl, read.textures}, out);
}

bool QuadRenderer::draws_shapes(DrawKind kind, uint32_t material, const RibbonWay& way) const {
    return materials_ && materials_->shape_pipeline(kind, material, way) != nullptr;
}

bool QuadRenderer::bind_shapes(WGPURenderPassEncoder pass, DrawKind kind, uint32_t material,
                               const RibbonWay& way) const {
    return materials_ && materials_->bind_shapes(pass, kind, material, way);
}

mat::Cache* QuadRenderer::material_cache(uint32_t material) {
    return materials_ ? materials_->cache(material) : nullptr;
}

const mat::Cache* QuadRenderer::material_cache(uint32_t material) const {
    return materials_ ? std::as_const(*materials_).cache(material) : nullptr;
}

bool QuadRenderer::upload(std::span<const Quad> quads, uint32_t screen_w, uint32_t screen_h,
                          std::span<const QuadParams> params) {
    uploaded_ = 0;
    if (device_ == nullptr || quads.size() > capacity_ || screen_w == 0 || screen_h == 0)
        return false;
    if (!params.empty() && !materials_) return false;
    if (materials_ && !materials_->upload(params)) return false;
    const float screen[4] = {static_cast<float>(screen_w), static_cast<float>(screen_h), 0, 0};
    wgpuQueueWriteBuffer(queue_, screen_, 0, screen, sizeof(screen));
    if (!quads.empty())
        wgpuQueueWriteBuffer(queue_, instances_, 0, quads.data(), quads.size_bytes());
    if (trims_) trims_->upload(quads);
    uploaded_ = static_cast<uint32_t>(quads.size());
    return true;
}

uint32_t QuadRenderer::draw(WGPURenderPassEncoder pass, std::span<const QuadRun> runs) const {
    if (pipeline_ == nullptr || uploaded_ == 0) return 0;
    uint32_t draws = 0;
    Bound bound = Bound::Nothing;
    for (const QuadRun& r : runs) {
        if (r.count == 0 || r.texture >= textures_.size()) continue;
        if (r.first > uploaded_ || r.count > uploaded_ - r.first) continue;
        if (r.material != NO_MATERIAL) {
            if (!materials_ || !materials_->bind(pass, r)) continue;
            bound = Bound::Material;
            wgpuRenderPassEncoderSetVertexBuffer(pass, 0, instances_, uint64_t{r.first} * sizeof(Quad),
                                                 uint64_t{r.count} * sizeof(Quad));
        } else if (const Bound want = trims_ && trims_->covers(r) ? Bound::Trimmed : Bound::Whole; want != bound) {
            if (want == Bound::Trimmed) trims_->bind(pass);
            else wgpuRenderPassEncoderSetPipeline(pass, pipeline_);
            if (bound == Bound::Nothing || bound == Bound::Material)
                wgpuRenderPassEncoderSetVertexBuffer(pass, 0, instances_, 0, uint64_t{uploaded_} * sizeof(Quad));
            bound = want;
        }
        wgpuRenderPassEncoderSetBindGroup(pass, 0, textures_[r.texture].group, 0, nullptr);
        wgpuRenderPassEncoderDraw(pass, bound == Bound::Trimmed ? QUAD_TRIM_VERTICES : 6, r.count, 0,
                                  bound == Bound::Material ? 0 : r.first);
        ++draws;
    }
    return draws;
}

void QuadRenderer::shutdown() {
    materials_.reset();
    trims_.reset();
    for (Texture& t : textures_) {
        if (t.group) wgpuBindGroupRelease(t.group);
        if (t.view) wgpuTextureViewRelease(t.view);
        if (t.texture) wgpuTextureRelease(t.texture);
    }
    textures_.clear();
    if (screen_) wgpuBufferRelease(screen_);
    if (instances_) wgpuBufferRelease(instances_);
    if (pipeline_) wgpuRenderPipelineRelease(pipeline_);
    if (layout_) wgpuBindGroupLayoutRelease(layout_);
    screen_ = instances_ = nullptr;
    pipeline_ = nullptr;
    layout_ = nullptr;
    device_ = nullptr;
    queue_ = nullptr;
    capacity_ = uploaded_ = 0;
    texel_ = WGPUTextureFormat_RGBA8Unorm;
    target_ = {};
}

} // namespace render
