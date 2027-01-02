#include "ribbon_texture.hpp"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <limits>

namespace render {

bool ribbon_texture_valid(const RibbonStyle& style) {
    const RibbonTexture& t = style.texture;
    return std::isfinite(t.repeat) && t.repeat >= 0 && (!t.along_path || style.fill.kind == PaintKind::Texture);
}

void fill_ribbon_texture(RibbonShape& shape, const RibbonStyle& style, double start) {
    if (!style.texture.along_path) return;
    const float* texels = style.fill.texels;
    const float told = style.texture.repeat > 0 ? style.texture.repeat : style.width * (texels[2] / texels[3]);
    const float seen = std::clamp(told, 1 / shape.scale, std::numeric_limits<float>::max());
    const float period = style.closed ? shape.length / std::max(std::round(shape.length / seen), 1.0f) : seen;
    const float turned = static_cast<float>(std::fmod(start, double{seen})) * (period / seen);
    const float axis[] = {turned, -0.5f, period, 1};
    std::copy(std::begin(axis), std::end(axis), shape.axis);
    shape.flags |= RIBBON_ALONG_PATH;
}

} // namespace render
