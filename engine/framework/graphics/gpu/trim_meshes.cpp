#include "trim_meshes.hpp"

#include <algorithm>
#include <vector>

namespace framework::graphics {

bool load_trims(render::QuadRenderer& renderer, const TrimTable& trims, std::span<const uint64_t> textures) {
    constexpr float TEXEL = 1.0f / TRIM_TEXEL;
    std::vector<render::QuadTrim> meshes(trims.rows().size());
    for (std::size_t i = 0; i < meshes.size(); ++i) {
        const TrimRow& r = trims.rows()[i];
        const auto owner = std::ranges::find(textures, r.texture_guid);
        if (owner != textures.end()) meshes[i].texture[0] = static_cast<uint32_t>(owner - textures.begin());
        const uint16_t cell[4] = {r.x, r.y, r.w, r.h};
        for (uint32_t k = 0; k < 4; ++k) meshes[i].cell[k] = cell[k];
        for (uint32_t k = 0; k < TRIM_POINTS; ++k) {
            meshes[i].points[k][0] = r.points[k].x * TEXEL;
            meshes[i].points[k][1] = r.points[k].y * TEXEL;
        }
    }
    return renderer.load_trims(meshes);
}

} // namespace framework::graphics
