#include "validate.hpp"

#include <webgpu/webgpu.h>

#include <cstring>
#include <utility>

#include "effect_module.hpp"
#include "hash.hpp"
#include "pipeline.hpp"
#include "quad_gpu.hpp"
#include "shape_set.hpp"
#include "validate_device.hpp"
#include "wgpu_error.hpp"

namespace mat {
namespace {

// Целевые бэкенды спеки #2: Metal, Vulkan, D3D12. На одной машине их столько, сколько дала ОС, —
// полный охват собирается тремя прогонами CI, а не одним.
const WGPUBackendType TARGETS[] = {WGPUBackendType_Metal, WGPUBackendType_Vulkan,
                                   WGPUBackendType_D3D12};

constexpr render::RibbonBuild BOTH_WAYS[] = {render::RibbonBuild::Auto, render::RibbonBuild::Cpu};

ShaderDiag missing_entry(const std::string& file, const char* entry) {
    ShaderDiag d;
    d.file = file;
    d.message = std::string("no entry point `") + entry + "` in the library module";
    return d;
}

void validate_target(WGPUDevice dev, const std::string& file, const char* wgsl, const Table& table,
                     WGPUTextureFormat target, BackendReport& r) {
    const detail::EffectModule composed = detail::compose_effects(
        wgsl, detail::effect_entries(table), render::srgb_format(target));
    detail::error_scope_begin(dev);
    WGPUShaderModule module = detail::make_module(dev, composed.wgsl.c_str());
    std::string module_err = detail::error_scope_end(dev);
    if (!module_err.empty()) {
        r.diags.push_back(detail::locate(parse_wgpu_error(file, module_err), composed));
        if (module) wgpuShaderModuleRelease(module);
        return;   // пайплайны по несобравшемуся модулю дали бы отказ на каждый материал разом
    }
    WGPUBindGroupLayout aux = detail::make_aux_layout(dev);
    WGPUPipelineLayout layout = detail::make_effect_layout(dev, aux);

    // Ключ тот же, что у кэша (точка входа + смешивание): валидатор обязан проверить ровно те
    // пайплайны, что построит рантайм, — ни больше, ни меньше.
    std::vector<std::pair<uint64_t, uint8_t>> seen;
    for (uint32_t i = 0; i < table.count(); ++i) {
        const MaterialRow& row = table.row(i);
        const char* entry = table.shader(i);
        const std::pair<uint64_t, uint8_t> key{asset::fnv1a(entry, std::strlen(entry)), row.blend};
        bool dup = false;
        for (const auto& k : seen) dup = dup || k == key;
        if (dup) continue;
        seen.push_back(key);
        if (!detail::has_entry(wgsl, entry)) {
            r.diags.push_back(missing_entry(file, entry));
            continue;
        }
        detail::error_scope_begin(dev);
        WGPURenderPipeline p = detail::make_pipeline(
            dev, layout, module, detail::wrapped_entry(entry).c_str(), row.blend, target);
        std::string err = detail::error_scope_end(dev);
        if (err.empty()) ++r.pipelines;
        else r.diags.push_back(detail::locate(parse_wgpu_error(file, err), composed));
        if (p) wgpuRenderPipelineRelease(p);
    }
    ShapeSet shapes;
    if (r.diags.empty()) {
        shapes.build(dev, target, shape_requests(table), wgsl, file, BOTH_WAYS);
        r.pipelines += shapes.created();
        r.diags.insert(r.diags.end(), shapes.diags().begin(), shapes.diags().end());
    }
    wgpuPipelineLayoutRelease(layout);
    wgpuBindGroupLayoutRelease(aux);
    wgpuShaderModuleRelease(module);
}

void validate_on(WGPUDevice dev, const std::string& file, const char* wgsl, const Table& table,
                 BackendReport& r) {
    for (const WGPUTextureFormat target :
         {WGPUTextureFormat_RGBA8Unorm, WGPUTextureFormat_RGBA8UnormSrgb}) {
        validate_target(dev, file, wgsl, table, target, r);
        if (!r.diags.empty()) return;
    }
}

} // namespace

uint32_t ValidateResult::checked() const {
    uint32_t n = 0;
    for (const BackendReport& r : backends) n += r.available ? 1u : 0u;
    return n;
}

uint32_t ValidateResult::diagnostics() const {
    uint32_t n = 0;
    for (const BackendReport& r : backends) n += static_cast<uint32_t>(r.diags.size());
    return n;
}

bool validate_library(const std::string& file, const char* wgsl, const Table& table,
                      ValidateResult& out) {
    out.backends.clear();
    out.materials = table.count();
    if (!wgsl) {
        BackendReport r;
        r.backend = "none";
        r.diags.push_back(ShaderDiag{file, 0, 0, "library module is empty"});
        out.backends.push_back(std::move(r));
        return false;
    }
    for (WGPUBackendType b : TARGETS) {
        BackendReport r;
        r.backend = backend_name(b);
        ValidationDevice vd;
        if (!vd.open(b, r.skip_reason)) {
            out.backends.push_back(std::move(r));
            continue;
        }
        r.available = true;
        validate_on(vd.device, file, wgsl, table, r);
        vd.close();
        out.backends.push_back(std::move(r));
    }
    return out.diagnostics() == 0;
}

} // namespace mat
