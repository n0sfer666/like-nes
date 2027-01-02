#include "material_cache.hpp"

#include <cstdio>

#include "pipeline.hpp"
#include "quad_gpu.hpp"
#include "wgpu_error.hpp"

namespace mat {
namespace {

constexpr const char* FALLBACK_ENTRY = "fs_fallback";

}

bool Cache::srgb() const { return render::srgb_format(target_.color); }

bool Cache::init(const CacheDesc& d) {
    if (!d.device || !d.table) return false;
    device_ = d.device;
    target_ = d.target;
    ribbons_ = d.ribbons;
    table_ = d.table;
    wgsl_ = d.wgsl ? d.wgsl : "";

    aux_layout_ = detail::make_aux_layout(device_);
    layout_ = detail::make_effect_layout(device_, aux_layout_);

    // Запасной путь поднимается ПЕРВЫМ и до всякого материала: кэш, который создаёт запасное только
    // в момент отказа, отказывает дважды подряд там, где отказал один раз.
    const char* fallback[] = {FALLBACK_ENTRY};
    fallback_module_ = detail::make_module(
        device_, detail::compose_effects(detail::fallback_wgsl(), fallback, srgb()).wgsl.c_str());
    fallback_ = fallback_module_
                    ? detail::make_pipeline(device_, layout_, fallback_module_,
                                            detail::wrapped_entry(FALLBACK_ENTRY).c_str(),
                                            static_cast<uint8_t>(Blend::Alpha), target_)
                    : nullptr;
    if (!fallback_) {
        std::fprintf(stderr,
                     "[material] fallback pipeline failed to build: nothing to draw with\n");
        return false;
    }
    if (!build_shape_fallback()) return false;
    const detail::EffectModule module =
        detail::compose_effects(wgsl_.c_str(), detail::effect_entries(*table_), srgb());
    detail::error_scope_begin(device_);
    module_ = detail::make_module(device_, module.wgsl.c_str());
    const std::string err = detail::error_scope_end(device_);
    if (!err.empty()) {
        const ShaderDiag diag = detail::locate(parse_wgpu_error("effects.wgsl", err), module);
        std::fprintf(stderr, "%s\n", format_diag(diag).c_str());
        if (module_) wgpuShaderModuleRelease(module_);
        module_ = nullptr;
    }
    if (!module_ || wgsl_.empty())
        std::fprintf(stderr,
                     "[material] effect library failed to build: every material falls back\n");
    return true;
}

void Cache::shutdown() {
    for (const Entry& e : entries_) {
        if (e.pipe && e.pipe != fallback_) wgpuRenderPipelineRelease(e.pipe);
    }
    entries_.clear();
    shapes_.clear();
    shape_fallback_.clear();
    if (fallback_) wgpuRenderPipelineRelease(fallback_);
    if (module_) wgpuShaderModuleRelease(module_);
    if (fallback_module_) wgpuShaderModuleRelease(fallback_module_);
    if (layout_) wgpuPipelineLayoutRelease(layout_);
    if (aux_layout_) wgpuBindGroupLayoutRelease(aux_layout_);
    fallback_ = nullptr;
    module_ = nullptr;
    fallback_module_ = nullptr;
    layout_ = nullptr;
    aux_layout_ = nullptr;
    device_ = nullptr;
    table_ = nullptr;
    // Счётчики гасятся вместе с объектами, которые они считали: иначе повторный `init` печатал бы
    // «3 pipeline(s)» ещё до первого прогрева, а число это стоит утверждением в гейте 8.
    created_ = 0;
    fallbacks_ = 0;
    reloads_ = 0;
    wgsl_.clear();
}

PipelineKey Cache::key_of(uint32_t material) const {
    return pipeline_key(table_->shader(material), table_->row(material).blend);
}

WGPURenderPipeline Cache::ready(uint32_t material) const {
    if (!table_ || material >= table_->count()) return fallback_;
    WGPURenderPipeline hit = find(key_of(material));
    return hit ? hit : fallback_;
}

WGPURenderPipeline Cache::find(const PipelineKey& k) const {
    for (const Entry& e : entries_) {
        if (e.key == k) return e.pipe;
    }
    return nullptr;
}

WGPURenderPipeline Cache::build(const char* entry, uint8_t blend) {
    if (!module_ || !detail::has_entry(wgsl_.c_str(), entry)) {
        std::fprintf(stderr, "[material] no entry point `%s` in the library: falling back\n",
                     entry);
        return nullptr;
    }
    detail::error_scope_begin(device_);
    WGPURenderPipeline p = detail::make_pipeline(
        device_, layout_, module_, detail::wrapped_entry(entry).c_str(), blend, target_);
    const std::string err = detail::error_scope_end(device_);
    if (!p || !err.empty()) {
        std::fprintf(stderr, "[material] pipeline `%s` refused by the validator: falling back\n", entry);
        if (p) wgpuRenderPipelineRelease(p);
        return nullptr;
    }
    ++created_;
    return p;
}

WGPURenderPipeline Cache::pipeline(uint32_t material) {
    if (!table_ || material >= table_->count()) {
        ++fallbacks_;
        return fallback_;
    }
    const PipelineKey key = key_of(material);
    if (WGPURenderPipeline hit = find(key)) {
        if (hit == fallback_) ++fallbacks_;
        return hit;
    }
    WGPURenderPipeline p = build(table_->shader(material), key.blend);
    if (!p) {
        // Отказ запоминается ТОЙ ЖЕ записью: иначе материал со сломанным шейдером тратит попытку
        // компиляции каждый кадр, и `pipelines_created()` перестаёт быть утверждением о разогреве.
        ++fallbacks_;
        p = fallback_;
    }
    entries_.push_back(Entry{key, p});
    return p;
}

void Cache::warm_up() {
    if (!table_) return;
    for (uint32_t i = 0; i < table_->count(); ++i) pipeline(i);
    warm_up_shapes();
}

} // namespace mat
