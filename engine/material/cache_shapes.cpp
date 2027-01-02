#include <cstdio>

#include "material_cache.hpp"
#include "pipeline.hpp"

namespace mat {
namespace {

constexpr ShapeRequest FALLBACK{"fs_fallback", static_cast<uint8_t>(Blend::Alpha)};

}

bool Cache::build_shape_fallback() {
    if (shape_requests(*table_).empty()) return true;
    if (shape_fallback_.build(device_, target_, {&FALLBACK, 1}, detail::fallback_wgsl(), "fallback.wgsl",
                              {&ribbons_, 1}))
        return true;
    std::fprintf(stderr, "[material] fallback pipelines for shapes failed to build\n");
    return false;
}

void Cache::warm_up_shapes() {
    const std::vector<ShapeRequest> wanted = shape_requests(*table_);
    if (wanted.empty() || !shapes_.empty() || !shapes_.diags().empty()) return;
    shapes_.build(device_, target_, wanted, wgsl_.c_str(), "effects.wgsl", {&ribbons_, 1});
    for (const ShaderDiag& d : shapes_.diags())
        std::fprintf(stderr, "%s\n[material] a shape pipeline is refused: falling back\n", format_diag(d).c_str());
    created_ += shapes_.created();
    fallbacks_ += (static_cast<uint32_t>(wanted.size()) - shapes_.count()) * SHAPE_KINDS;
}

const ShapePipelines* Cache::ready_shapes(uint32_t material) const {
    if (!table_ || material >= table_->count() || !table_->shapes(material)) return nullptr;
    const ShapePipelines* hit = shapes_.find(key_of(material));
    return hit ? hit : shape_fallback_.find(pipeline_key(FALLBACK.entry, FALLBACK.blend));
}

} // namespace mat
