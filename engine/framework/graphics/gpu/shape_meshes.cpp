#include "shape_meshes.hpp"

#include <vector>

namespace framework::graphics {

static_assert(SHAPE_OUT_ONE == render::MESH_OUT_ONE);

bool load_shapes(render::MeshRenderer& renderer, const ShapeTable& shapes) {
    std::vector<render::MeshVertex> vertices;
    vertices.reserve(shapes.vertices().size());
    for (const ShapeVertex& v : shapes.vertices())
        vertices.push_back({v.x, v.y, v.depth, v.thick, v.out_x, v.out_y});
    std::vector<render::MeshPart> parts;
    for (uint32_t i = 0; i < shapes.count(); ++i) {
        const ShapeView s = shapes.shape(i);
        parts.push_back({s.first_vertex, s.row->vertex_count, s.first_index, s.row->index_count,
                         s.row->rim_index_count});
    }
    return renderer.load(vertices, shapes.indices(), parts);
}

} // namespace framework::graphics
