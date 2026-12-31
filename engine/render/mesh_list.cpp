#include "mesh_list.hpp"

#include <algorithm>
#include <iterator>

#include "shape_check.hpp"

namespace render {
namespace {

MeshInstance instance_of(uint32_t mesh, const ShapePlace& place, const ShapePaint& fill, bool soft) {
    MeshInstance m{{place.at.x, place.at.y, place.dir.x, place.dir.y}};
    std::copy(std::begin(fill.axis), std::end(fill.axis), m.axis);
    std::copy(std::begin(fill.texels), std::end(fill.texels), m.texels);
    m.rgba = fill.rgba;
    m.rgba_end = fill.rgba_end;
    m.scale = place.scale;
    m.flags = static_cast<uint32_t>(fill.kind) | (soft ? SHAPE_SOFT : 0u);
    m.mesh = mesh;
    return m;
}

} // namespace

bool MeshList::push(DrawList& draws, int16_t layer, uint32_t mesh, const ShapePlace& place,
                    const ShapePaint& fill, bool soft, const ShapeMaterial& material) {
    if (mesh == NO_MESH || !place_valid(place) || fill.kind == PaintKind::None || !paint_valid(fill) ||
        !material_valid(material)) {
        ++rejected_;
        return false;
    }
    if (count_ == instances_.size() || !material_fits(material, count_, params_)) {
        ++dropped_;
        return false;
    }
    const uint32_t texture = fill.kind == PaintKind::Texture ? fill.texture : ANY_TEXTURE;
    if (!draws.push(DrawKind::Meshes, layer, {count_, 1, texture, material.material, count_})) return false;
    if (material.material != NO_MATERIAL) params_[count_] = material.params;
    instances_[count_++] = instance_of(mesh, place, fill, soft);
    return true;
}

} // namespace render
