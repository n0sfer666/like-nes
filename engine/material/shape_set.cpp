#include "shape_set.hpp"

#include <algorithm>
#include <array>
#include <cstring>
#include <utility>

#include "effect_module.hpp"
#include "field_pipeline.hpp"
#include "field_wgsl.hpp"
#include "hash.hpp"
#include "mesh_pipeline.hpp"
#include "mesh_wgsl.hpp"
#include "pipeline.hpp"
#include "quad_gpu.hpp"
#include "ribbon_cover_wgsl.hpp"
#include "ribbon_dash_wgsl.hpp"
#include "ribbon_texture_wgsl.hpp"
#include "ribbon_layout.hpp"
#include "ribbon_segment_wgsl.hpp"
#include "ribbon_wgsl.hpp"
#include "shape_effect_wgsl.hpp"
#include "wgpu_error.hpp"

namespace mat {
namespace {

std::string prologue(WGPUTextureFormat target) {
    return render::shape_source(target) + render::FIELD_DISTANCE_WGSL + render::FIELD_SHAPE_WGSL + render::MESH_WGSL +
           render::SHAPE_EFFECT_WGSL + render::MESH_EFFECT_WGSL + render::FIELD_EFFECT_WGSL +
           render::RIBBON_SHAPE_WGSL + render::RIBBON_OUT_WGSL + render::RIBBON_SEGMENT_WGSL +
           render::RIBBON_PLACE_WGSL + render::RIBBON_VERTEX_WGSL + render::RIBBON_COVER_WGSL +
           render::RIBBON_WAY_WGSL + render::RIBBON_DASH_WGSL + render::RIBBON_TEXTURE_WGSL +
           render::RIBBON_SPOT_WGSL + render::RIBBON_EFFECT_WGSL;
}

std::string mesh_entry(const std::string& entry) { return "mesh_entry_" + entry; }

std::string field_entry(const std::string& entry) { return "field_entry_" + entry; }

std::string ribbon_entry(const std::string& entry) { return "ribbon_entry_" + entry; }

const detail::EntryWrapper WRAPPERS[] = {
    [](const std::string& entry) {
        return "@fragment fn " + mesh_entry(entry) + "(in: MeshEffectOut) -> @location(0) vec4<f32> { return mesh_result(" +
               entry + "(mesh_sprite(in)), in); }";
    },
    [](const std::string& entry) {
        return "@fragment fn " + field_entry(entry) +
               "(in: FieldEffectOut) -> @location(0) vec4<f32> { return field_result(" + entry + "(field_sprite(in)), in); }";
    },
    [](const std::string& entry) {
        return "@fragment fn " + ribbon_entry(entry) +
               "(in: RibbonOut) -> @location(0) vec4<f32> { return ribbon_result(" + entry + "(ribbon_sprite(in)), in); }";
    }};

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

std::array<WGPURenderPipeline, 4> all(const ShapePipelines& p) { return {p.mesh, p.field, p.ribbon, p.segment}; }

void release(const ShapePipelines& p) {
    for (WGPURenderPipeline pipe : all(p))
        if (pipe) wgpuRenderPipelineRelease(pipe);
}

ShapePipelines make_pipelines(WGPUDevice device, const render::PassFormat& target, const Layouts& layouts,
                              WGPUShaderModule module, const ShapeRequest& request) {
    const std::string mesh = mesh_entry(request.entry), field = field_entry(request.entry),
                      ribbon = ribbon_entry(request.entry);
    render::ShapeStages stages{module, "mesh_effect_vertex", mesh.c_str(), detail::blend_state(request.blend), layouts.aux};
    ShapePipelines out;
    out.mesh = render::make_mesh_pipeline(device, target, stages, layouts.texture, layouts.mesh);
    stages.vertex = "field_effect_vertex";
    stages.fragment = field.c_str();
    out.field = render::make_field_pipeline(device, target, stages, layouts.texture, layouts.field);
    stages.fragment = ribbon.c_str();
    stages.vertex = "ribbon_vertex";
    if (layouts.ribbon)
        out.ribbon = render::make_ribbon_pipeline(device, target, stages, layouts.texture, layouts.ribbon);
    stages.vertex = "ribbon_segment_vertex";
    if (layouts.segment)
        out.segment = render::make_segment_pipeline(device, target, stages, layouts.texture, layouts.segment);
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
    const detail::EffectModule composed = detail::compose_module(prologue(target.color), wgsl, names, WRAPPERS);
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
