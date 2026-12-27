#include "quad_materials.hpp"

#include <cstdio>
#include <utility>

#include "quad_gpu.hpp"

namespace render {
namespace {

constexpr uint8_t AUX_BINDING = 1;
constexpr uint8_t EMPTY_TEXEL[4] = {0, 0, 0, 0};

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

bool QuadMaterials::init(WGPUDevice device, WGPUQueue queue, WGPUTextureFormat target,
                         uint32_t capacity) {
    device_ = device;
    queue_ = queue;
    target_ = target;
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
    a.texture = make_rgba8_texture(device_, queue_, WGPUTextureFormat_RGBA8Unorm, source.rgba,
                                   source.width, source.height);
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
    const int32_t at = set.table.texture_at(row, AUX_BINDING);
    if (at < 0) {
        set.aux_of.push_back(0);
        return true;
    }
    const mat::TextureRow& wanted = set.table.texture(static_cast<uint32_t>(at));
    for (uint32_t i = 1; i < set.aux.size(); ++i) {
        if (set.aux[i].guid != wanted.guid) continue;
        set.aux_of.push_back(i);
        return true;
    }
    for (const MaterialTexture& t : source.textures) {
        if (t.guid != wanted.guid) continue;
        if (!add_aux(set, t)) break;
        set.aux_of.push_back(static_cast<uint32_t>(set.aux.size() - 1));
        return true;
    }
    std::fprintf(stderr, "[material] `%s`: no usable texture for slot `%s`\n",
                 set.table.name(set.table.row(row).name_off), set.table.name(wanted.name_off));
    return false;
}

bool QuadMaterials::add(const MaterialSource& source, MaterialSet& out) {
    out = MaterialSet{};
    if (source.table == nullptr || source.wgsl == nullptr || source.table->count() == 0)
        return false;
    auto set = std::make_unique<Set>();
    const std::span<const uint8_t> bytes = source.table->bytes();
    set->bytes = std::make_shared<const std::vector<uint8_t>>(bytes.begin(), bytes.end());
    if (set->table.load(set->bytes->data(), set->bytes->size()) != mat::LoadResult::Ok) return false;
    set->first = next_;
    mat::CacheDesc desc;
    desc.device = device_;
    desc.queue = queue_;
    desc.target = target_;
    desc.table = &set->table;
    desc.wgsl = source.wgsl;
    if (!set->cache.init(desc)) return false;
    if (!add_aux(*set, MaterialTexture{0, EMPTY_TEXEL, 1, 1})) return false;
    for (uint32_t row = 0; row < set->table.count(); ++row)
        if (!pick_aux(*set, source, row)) return false;
    set->cache.warm_up();
    out.bytes_ = set->bytes;
    out.table_ = set->table;
    out.first_ = set->first;
    next_ += set->table.count();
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
        if (material >= s->first && material - s->first < s->table.count()) return s.get();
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
    const uint32_t row = run.material - set->first;
    wgpuRenderPassEncoderSetPipeline(pass, set->cache.ready(row));
    wgpuRenderPassEncoderSetBindGroup(pass, 1, set->aux[set->aux_of[row]].group, 0, nullptr);
    wgpuRenderPassEncoderSetVertexBuffer(pass, 1, params_, uint64_t{run.params} * sizeof(QuadParams),
                                         uint64_t{run.count} * sizeof(QuadParams));
    return true;
}

} // namespace render
