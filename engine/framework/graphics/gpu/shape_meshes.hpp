#pragma once
#include "mesh_batch.hpp"
#include "shape_read.hpp"

namespace framework::graphics {

static_assert(NO_SHAPE == render::NO_MESH);

bool load_shapes(render::MeshRenderer& renderer, const ShapeTable& shapes);

} // namespace framework::graphics
