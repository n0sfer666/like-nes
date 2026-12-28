#pragma once
#include <cstdint>
#include <span>

#include "draw_list.hpp"
#include "layer_quads.hpp"

namespace framework::graphics {

QuadStats draw_sprites(render::DrawList& draws, const SpriteList& list, std::span<const Batch> batches,
                       const tilemap::VisualMap& map, std::span<const TextureSize> sizes,
                       std::span<render::Quad> quads, uint32_t base);

} // namespace framework::graphics
