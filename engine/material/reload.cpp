#include <string>
#include <vector>

#include "material_cache.hpp"
#include "pipeline.hpp"
#include "wgpu_error.hpp"

// Горячая замена библиотеки (гейт 3 спеки #18) — отдельным TU от `cache.cpp` по предмету: у кэша
// вопрос «какой пайплайн у этого материала», здесь — «чем заменить ВЕСЬ набор, ничего не сломав».
//
// Собирается ПОЛНЫЙ набор на стороне и только потом меняется местами. Замена по одному пайплайну
// оставила бы после битой правки половину библиотеки от нового текста, а половину от старого — и
// это состояние хуже обоих: предыдущий вариант в нём уже не жив, а новый ещё не работает.
namespace mat {
namespace {

struct Staged {
    PipelineKey key;
    WGPURenderPipeline pipe;
};

void release(std::vector<Staged>& staged) {
    for (const Staged& s : staged) wgpuRenderPipelineRelease(s.pipe);
    staged.clear();
}

} // namespace

bool Cache::reload(const char* wgsl, const std::string& file, ShaderDiag& diag) {
    if (!device_ || !table_ || !wgsl) {
        diag = ShaderDiag{file, 0, 0, "hot-reload asked of a cache that never started"};
        return false;
    }
    const detail::EffectModule composed =
        detail::compose_effects(wgsl, detail::effect_entries(*table_), srgb());
    detail::error_scope_begin(device_);
    WGPUShaderModule module = detail::make_module(device_, composed.wgsl.c_str());
    const std::string module_err = detail::error_scope_end(device_);
    // Указатель тут ничего не значит: битый модуль приезжает НЕНУЛЕВЫМ, и правду говорит только
    // область ошибки — та же улика, на которой стоит валидатор бейка.
    if (!module_err.empty()) {
        diag = detail::locate(parse_wgpu_error(file, module_err), composed);
        if (module) wgpuShaderModuleRelease(module);
        return false;
    }

    std::vector<Staged> staged;
    bool ok = true;
    for (uint32_t i = 0; i < table_->count() && ok; ++i) {
        const MaterialRow& row = table_->row(i);
        const char* entry = table_->shader(i);
        const PipelineKey key = pipeline_key(entry, row.blend);
        bool dup = false;
        for (const Staged& s : staged) dup = dup || s.key == key;
        if (dup) continue;
        if (!detail::has_entry(wgsl, entry)) {
            diag = ShaderDiag{file, 0, 0,
                              std::string("no entry point `") + entry + "` in the library module"};
            ok = false;
            break;
        }
        detail::error_scope_begin(device_);
        WGPURenderPipeline p =
            detail::make_pipeline(device_, layout_, module, detail::wrapped_entry(entry).c_str(),
                                  row.blend, target_);
        const std::string err = detail::error_scope_end(device_);
        if (!err.empty()) {
            diag = detail::locate(parse_wgpu_error(file, err), composed);
            if (p) wgpuRenderPipelineRelease(p);
            ok = false;
            break;
        }
        staged.push_back(Staged{key, p});
    }
    ShapeSet shapes;
    if (ok && !shapes.build(device_, target_, shape_requests(*table_), wgsl, file, {&ribbons_, 1})) {
        diag = shapes.diags().front();
        ok = false;
    }
    if (!ok) {
        release(staged);
        wgpuShaderModuleRelease(module);
        return false;
    }

    for (const Entry& e : entries_) {
        if (e.pipe && e.pipe != fallback_) wgpuRenderPipelineRelease(e.pipe);
    }
    entries_.clear();
    for (const Staged& s : staged) entries_.push_back(Entry{s.key, s.pipe});
    if (module_) wgpuShaderModuleRelease(module_);
    module_ = module;
    wgsl_ = wgsl;
    shapes_.swap(shapes);
    created_ += static_cast<uint32_t>(staged.size()) + shapes_.created();
    ++reloads_;
    return true;
}

} // namespace mat
