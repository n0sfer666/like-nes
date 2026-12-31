#pragma once
#include <cstdint>
#include <span>

#include "quad_batch.hpp"
#include "trim_read.hpp"

namespace framework::graphics {

static_assert(NO_TRIM == render::NO_TRIM && TRIM_POINTS == render::QUAD_TRIM_POINTS);

bool load_trims(render::QuadRenderer& renderer, const TrimTable& trims, std::span<const uint64_t> textures);

} // namespace framework::graphics
