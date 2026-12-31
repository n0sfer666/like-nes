#pragma once
#include <cstdint>

#include "quad_types.hpp"

namespace render {

struct ShapeMaterial {
    uint32_t material = NO_MATERIAL;
    QuadParams params{};
};

} // namespace render
