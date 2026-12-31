#include "shape_check.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

#include "draw_list.hpp"

namespace render {
namespace {

constexpr float UNIT_SLACK = 4e-3f;

} // namespace

bool all_finite(std::span<const float> values) {
    return std::all_of(values.begin(), values.end(), [](float v) { return std::isfinite(v); });
}

bool unit_dir(Point dir) { return std::abs(dir.x * dir.x + dir.y * dir.y - 1) <= UNIT_SLACK; }

bool place_valid(const ShapePlace& p) {
    const float values[] = {p.at.x, p.at.y, p.dir.x, p.dir.y, p.scale};
    return all_finite(values) && p.scale >= std::numeric_limits<float>::min() && unit_dir(p.dir);
}

bool paint_valid(const ShapePaint& p) {
    switch (p.kind) {
        case PaintKind::None:
        case PaintKind::Solid: return true;
        case PaintKind::Gradient:
            return all_finite(p.axis) && (p.axis[0] != p.axis[2] || p.axis[1] != p.axis[3]);
        case PaintKind::Texture:
            return all_finite(p.axis) && all_finite(p.texels) && p.axis[2] > 0 && p.axis[3] > 0 &&
                   p.texels[0] >= 0 && p.texels[1] >= 0 && p.texels[2] >= 1 && p.texels[3] >= 1 &&
                   p.texture != ANY_TEXTURE;
    }
    return false;
}

bool material_valid(const ShapeMaterial& material) {
    return material.material == NO_MATERIAL || all_finite(material.params.value);
}

bool material_fits(const ShapeMaterial& material, uint32_t at, std::span<const QuadParams> params) {
    return material.material == NO_MATERIAL || at < params.size();
}

} // namespace render
