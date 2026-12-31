#pragma once

namespace render {

struct ShapeEffect {
    float box[4] = {};
    float params[8] = {};
};
static_assert(sizeof(ShapeEffect) == 48);

} // namespace render
