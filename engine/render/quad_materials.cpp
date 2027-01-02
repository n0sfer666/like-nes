#include "quad_materials.hpp"

#include <cstdio>
#include <string>
#include <utility>

#include "material_bundle.hpp"
#include "quad_gpu.hpp"

namespace render {
namespace {

constexpr uint8_t EMPTY_TEXEL[4] = {0, 0, 0, 0};

bool accepts(const mat::Table& table, uint32_t row, const mat::TextureRow& wanted, bool data) {
    std::string error;
    if (same_use(table, row, wanted, data, error)) return true;
    std::fprintf(stderr, "[material] %s\n", error.c_str());
    return false;
}

WGPURenderPipeline pipeline_of(const mat::ShapePipelines& pipes, DrawKind kind, const RibbonWay& way) {
    const mat::RibbonPipelines& ribbons = way.build == RibbonBuild::Cpu ? pipes.segment : pipes.ribbon;
    switch (kind) {
        case DrawKind::Meshes: return pipes.mesh;
        case DrawKind::Fields: return pipes.field;
        case DrawKind::Ribbons: return way.once ? ribbons.once : ribbons.over;
        default: return nullptr;
    }
}

} // namespace

QuadMaterials::Set::~Set() {
    for (Aux& a : aux) {
        if (a.group) wgpuBindGroupRelease(a.group);
        if (a.view) wgpuTextureViewRelease(a.view);
        if (a.texture) wgpuTextureRelease(a.texture);
    }
    cache.shutdown();
}

QuadMaterials::~QuadMaterials() {
    sets_.clear();
    if (params_) wgpuBufferRelease(params_);
}

bool QuadMaterials::init(WGPUDevice device, WGPUQueue queue, const PassFormat& target,
                         uint32_t capacity, RibbonBuild ribbons) {
    device_ = device;
    queue_ = queue;
    target_ = target;
    ribbons_ = ribbons;
    capacity_ = capacity;
    WGPUBufferDescriptor bd = {};
    bd.usage = WGPUBufferUsage_Vertex | WGPUBufferUsage_CopyDst;
    bd.size = uint64_t{capacity} * sizeof(QuadParams);
    params_ = wgpuDeviceCreateBuffer(device, &bd);
    return params_ != nullptr;
}

bool QuadMaterials::add_aux(Set& set, const MaterialTexture& source) {
    if (source.rgba == nullptr || source.width == 0 || source.height == 0) return false;
    Aux a;
    a.guid = source.guid;
    a.data = source.data;
    const WGPUTextureFormat format =
        source.data ? WGPUTextureFormat_RGBA8Unorm : WGPUTextureFormat_RGBA8UnormSrgb;
    a.texture = make_rgba8_texture(device_, queue_, format, source.rgba, source.width, source.height);
    if (a.texture) a.view = wgpuTextureCreateView(a.texture, nullptr);
    if (a.view) {
        WGPUBindGroupEntry entry = {};
        entry.binding = 0;
        entry.textureView = a.view;
        WGPUBindGroupDescriptor bgd = {};
        bgd.layout = set.cache.aux_layout();
        bgd.entryCount = 1;
        bgd.entries = &entry;
        a.group = wgpuDeviceCreateBindGroup(device_, &bgd);
    }
    set.aux.push_back(a);
    return a.group != nullptr;
}

bool QuadMaterials::pick_aux(Set& set, const MaterialSource& source, uint32_t row) {
    const mat::Table& table = set.rows->table;
    const int32_t at = table.texture_at(row, AUX_BINDING);
    if (at < 0) {
        set.aux_of.push_back(0);
        return true;
    }
    const mat::TextureRow& wanted = table.texture(static_cast<uint32_t>(at));
    for (uint32_t i = 1; i < set.aux.size(); ++i) {
        if (set.aux[i].guid != wanted.guid) continue;
        if (!accepts(table, row, wanted, set.aux[i].data)) return false;
        set.aux_of.push_back(i);
        return true;
    }
    for (const MaterialTexture& t : source.textures) {
        if (t.guid != wanted.guid) continue;
        if (!accepts(table, row, wanted, t.data)) return false;
        if (!add_aux(set, t)) break;
        set.aux_of.push_back(static_cast<uint32_t>(set.aux.size() - 1));
        return true;
    }
    std::fprintf(stderr, "[material] `%s`: no usable texture for slot `%s`\n",
                 table.name(table.row(row).name_off), table.name(wanted.name_off));
    return false;
}

bool QuadMaterials::add(const MaterialSource& source, MaterialSet& out) {
    out = MaterialSet{};
    if (source.table == nullptr || source.wgsl == nullptr || source.table->count() == 0)
        return false;
    auto set = std::make_unique<Set>();
    const std::span<const uint8_t> bytes = source.table->bytes();
    auto rows = std::make_shared<MaterialRows>();
    rows->bytes.assign(bytes.begin(), bytes.end());
    if (rows->table.load(rows->bytes.data(), rows->bytes.size()) != mat::LoadResult::Ok) return false;
    rows->first = next_;
    set->rows = std::move(rows);
    mat::CacheDesc desc;
    desc.device = device_;
    desc.queue = queue_;
    desc.target = target_;
    desc.ribbons = ribbons_;
    desc.table = &set->rows->table;
    desc.wgsl = source.wgsl;
    if (!set->cache.init(desc)) return false;
    if (!add_aux(*set, MaterialTexture{0, EMPTY_TEXEL, 1, 1})) return false;
    for (uint32_t row = 0; row < set->rows->table.count(); ++row)
        if (!pick_aux(*set, source, row)) return false;
    set->cache.warm_up();
    out.rows_ = set->rows;
    next_ += set->rows->table.count();
    sets_.push_back(std::move(set));
    return true;
}

bool QuadMaterials::upload(std::span<const QuadParams> params) {
    uploaded_ = 0;
    if (params.size() > capacity_) return false;
    if (!params.empty())
        wgpuQueueWriteBuffer(queue_, params_, 0, params.data(), params.size_bytes());
    uploaded_ = static_cast<uint32_t>(params.size());
    return true;
}

QuadMaterials::Set* QuadMaterials::set_of(uint32_t material) const {
    for (const std::unique_ptr<Set>& s : sets_)
        if (material >= s->rows->first && material - s->rows->first < s->rows->table.count())
            return s.get();
    return nullptr;
}

mat::Cache* QuadMaterials::cache(uint32_t material) {
    Set* set = set_of(material);
    return set ? &set->cache : nullptr;
}

const mat::Cache* QuadMaterials::cache(uint32_t material) const {
    const Set* set = set_of(material);
    return set ? &set->cache : nullptr;
}

bool QuadMaterials::bind(WGPURenderPassEncoder pass, const QuadRun& run) const {
    const Set* set = set_of(run.material);
    if (set == nullptr || run.params > uploaded_ || run.count > uploaded_ - run.params) return false;
    const uint32_t row = run.material - set->rows->first;
    wgpuRenderPassEncoderSetPipeline(pass, set->cache.ready(row));
    wgpuRenderPassEncoderSetBindGroup(pass, 1, set->aux[set->aux_of[row]].group, 0, nullptr);
    wgpuRenderPassEncoderSetVertexBuffer(pass, 1, params_, uint64_t{run.params} * sizeof(QuadParams),
                                         uint64_t{run.count} * sizeof(QuadParams));
    return true;
}

WGPURenderPipeline QuadMaterials::shape_pipeline(DrawKind kind, uint32_t material, const RibbonWay& way) const {
    const Set* set = set_of(material);
    const mat::ShapePipelines* pipes = set ? set->cache.ready_shapes(material - set->rows->first) : nullptr;
    return pipes ? pipeline_of(*pipes, kind, way) : nullptr;
}

bool QuadMaterials::bind_shapes(WGPURenderPassEncoder pass, DrawKind kind, uint32_t material,
                                const RibbonWay& way) const {
    WGPURenderPipeline pipeline = shape_pipeline(kind, material, way);
    if (pipeline == nullptr) return false;
    const Set* set = set_of(material);
    const uint32_t row = material - set->rows->first;
    wgpuRenderPassEncoderSetPipeline(pass, pipeline);
    wgpuRenderPassEncoderSetBindGroup(pass, 2, set->aux[set->aux_of[row]].group, 0, nullptr);
    return true;
}

} // namespace render
