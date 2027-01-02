#include "shape_set.hpp"

#include <algorithm>
#include <array>
#include <cstring>
#include <utility>

#include "effect_module.hpp"
#include "field_pipeline.hpp"
#include "hash.hpp"
#include "mesh_pipeline.hpp"
#include "pipeline.hpp"
#include "quad_gpu.hpp"
#include "ribbon_layout.hpp"
#include "shape_entries.hpp"
#include "wgpu_error.hpp"

namespace mat {
namespace {

struct Layouts {
    Layouts(WGPUDevice device, std::span<const render::RibbonBuild> ribbons)
        : texture(render::make_quad_layout(device)), mesh(render::make_mesh_layout(device)),
          field(render::make_field_layout(device)), aux(detail::make_aux_layout(device)) {
        for (const render::RibbonBuild build : ribbons) {
            if (build == render::RibbonBuild::Auto) ribbon = render::accepted_ribbon_layout(device, build);
            if (!segment && (!ribbon || build == render::RibbonBuild::Cpu))
                segment = render::accepted_ribbon_layout(device, render::RibbonBuild::Cpu);
        }
    }
    Layouts(const Layouts&) = delete;
    Layouts& operator=(const Layouts&) = delete;
    ~Layouts() {
        for (WGPUBindGroupLayout l : {texture, mesh, field, ribbon, segment, aux})
            if (l) wgpuBindGroupLayoutRelease(l);
    }
    WGPUBindGroupLayout texture, mesh, field, aux, ribbon = nullptr, segment = nullptr;
};

std::array<WGPURenderPipeline, 6> all(const ShapePipelines& p) {
    return {p.mesh, p.field, p.ribbon.over, p.ribbon.once, p.segment.over, p.segment.once};
}

void release(const ShapePipelines& p) {
    for (WGPURenderPipeline pipe : all(p))
        if (pipe) wgpuRenderPipelineRelease(pipe);
}

RibbonPipelines make_ribbons(WGPUDevice device, const render::PassFormat& target, render::ShapeStages stages,
                             const std::string& entry, WGPUBindGroupLayout texture, WGPUBindGroupLayout own,
                             decltype(&render::make_ribbon_pipeline) make) {
    if (own == nullptr) return {};
    const std::string over = ribbon_entry(entry), once = once_entry(entry);
    RibbonPipelines out;
    stages.fragment = over.c_str();
    out.over = make(device, target, stages, texture, own);
    if (!target.stencilled()) return out;
    stages.fragment = once.c_str();
    stages.layer = render::ShapeLayer::Once;
    out.once = make(device, target, stages, texture, own);
    return out;
}

ShapePipelines make_pipelines(WGPUDevice device, const render::PassFormat& target, const Layouts& layouts,
                              WGPUShaderModule module, const ShapeRequest& request) {
    const std::string mesh = mesh_entry(request.entry), field = field_entry(request.entry);
    render::ShapeStages stages{module, "mesh_effect_vertex", mesh.c_str(), detail::blend_state(request.blend), layouts.aux};
    ShapePipelines out;
    out.mesh = render::make_mesh_pipeline(device, target, stages, layouts.texture, layouts.mesh);
    stages.vertex = "field_effect_vertex";
    stages.fragment = field.c_str();
    out.field = render::make_field_pipeline(device, target, stages, layouts.texture, layouts.field);
    stages.vertex = "ribbon_vertex";
    out.ribbon = make_ribbons(device, target, stages, request.entry, layouts.texture, layouts.ribbon,
                              render::make_ribbon_pipeline);
    stages.vertex = "ribbon_segment_vertex";
    out.segment = make_ribbons(device, target, stages, request.entry, layouts.texture, layouts.segment,
                               render::make_segment_pipeline);
    return out;
}

} // namespace

PipelineKey pipeline_key(const char* entry, uint8_t blend) {
    return PipelineKey{asset::fnv1a(entry, std::strlen(entry)), blend};
}

std::vector<ShapeRequest> shape_requests(const Table& table) {
    std::vector<ShapeRequest> out;
    for (uint32_t i = 0; i < table.count(); ++i) {
        if (!table.shapes(i)) continue;
        const ShapeRequest r{table.shader(i), table.row(i).blend};
        const bool known = std::ranges::any_of(out, [&](const ShapeRequest& o) {
            return o.blend == r.blend && std::strcmp(o.entry, r.entry) == 0;
        });
        if (!known) out.push_back(r);
    }
    return out;
}

bool ShapeSet::build(WGPUDevice device, const render::PassFormat& target, std::span<const ShapeRequest> requests,
                     const char* wgsl, const std::string& file, std::span<const render::RibbonBuild> ribbons) {
    clear();
    if (requests.empty()) return true;
    std::vector<const char*> names;
    for (const ShapeRequest& r : requests)
        if (std::ranges::none_of(names, [&](const char* n) { return std::strcmp(n, r.entry) == 0; }))
            names.push_back(r.entry);
    const detail::EffectModule composed = detail::compose_module(shape_prologue(target.color), wgsl, names, shape_wrappers(target));
    detail::error_scope_begin(device);
    WGPUShaderModule module = detail::make_module(device, composed.wgsl.c_str());
    const std::string refused = detail::error_scope_end(device);
    if (!module || !refused.empty()) {
        diags_.push_back(detail::locate(parse_wgpu_error(file, refused), composed));
        if (module) wgpuShaderModuleRelease(module);
        return false;
    }
    const Layouts layouts(device, ribbons);
    for (const ShapeRequest& r : requests) {
        if (!detail::has_entry(wgsl, r.entry)) {
            diags_.push_back({file, 0, 0, std::string("no entry point `") + r.entry + "` in the library module"});
            continue;
        }
        detail::error_scope_begin(device);
        const ShapePipelines pipes = make_pipelines(device, target, layouts, module, r);
        const std::string error = detail::error_scope_end(device);
        if (error.empty() && pipes.mesh && pipes.field) {
            entries_.push_back({pipeline_key(r.entry, r.blend), pipes});
            continue;
        }
        diags_.push_back(detail::locate(parse_wgpu_error(file, error), composed));
        release(pipes);
    }
    wgpuShaderModuleRelease(module);
    return diags_.empty();
}

uint32_t ShapeSet::created() const {
    uint32_t count = 0;
    for (const Entry& e : entries_)
        for (WGPURenderPipeline pipe : all(e.pipes)) count += pipe != nullptr ? 1 : 0;
    return count;
}

void ShapeSet::clear() {
    for (const Entry& e : entries_) release(e.pipes);
    entries_.clear();
    diags_.clear();
}

void ShapeSet::swap(ShapeSet& other) {
    entries_.swap(other.entries_);
    diags_.swap(other.diags_);
}

const ShapePipelines* ShapeSet::find(const PipelineKey& key) const {
    const auto at = std::ranges::find(entries_, key, &Entry::key);
    return at == entries_.end() ? nullptr : &at->pipes;
}

} // namespace mat
