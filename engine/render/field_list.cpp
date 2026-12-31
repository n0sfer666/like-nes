#include "field_list.hpp"

#include <algorithm>

#include "field_shape.hpp"
#include "shape_check.hpp"

namespace render {
namespace {

bool style_valid(const ShapeStyle& s) {
    const float values[] = {s.stroke, s.merge};
    return all_finite(values) && s.stroke >= 0 && s.merge >= 0 && paint_valid(s.fill) &&
           (s.fill.kind != PaintKind::None || s.stroke > 0);
}

ShapeInstance instance_of(std::span<const FieldCell> cells, uint32_t first, const ShapePlace& place,
                          const ShapeStyle& style) {
    const float pixel = 1 / place.scale;
    const FieldBounds b = cells_bounds(cells, style.merge);
    ShapeInstance s{{place.at.x, place.at.y, place.dir.x, place.dir.y},
                    {b.min_x - pixel, b.min_y - pixel, b.max_x + pixel, b.max_y + pixel}};
    s.scale = place.scale;
    s.merge = style.merge;
    if (style.stroke > 0) {
        s.stroke = std::max(style.stroke, pixel);
        s.stroke_fade = style.stroke / s.stroke;
    }
    s.first = first;
    s.count = static_cast<uint32_t>(cells.size());
    s.flags = static_cast<uint32_t>(style.fill.kind) | (style.soft ? SHAPE_SOFT : 0u);
    s.stroke_rgba = style.stroke_rgba;
    s.rgba = style.fill.rgba;
    s.rgba_end = style.fill.rgba_end;
    std::copy(std::begin(style.fill.axis), std::end(style.fill.axis), s.axis);
    std::copy(std::begin(style.fill.texels), std::end(style.fill.texels), s.texels);
    return s;
}

} // namespace

FieldList::FieldList(std::span<FieldCell> cells, std::span<ShapeInstance> shapes, std::span<QuadParams> params)
    : cells_(cells), shapes_(shapes), params_(params) {}

void FieldList::clear() { cell_count_ = shape_count_ = rejected_ = dropped_ = 0; }

bool FieldList::push(DrawList& draws, int16_t layer, std::span<const Field> fields, const ShapePlace& place,
                     const ShapeStyle& style, const ShapeMaterial& material) {
    if (fields.empty() || fields.size() > MAX_SHAPE_FIELDS || !place_valid(place) || !style_valid(style) ||
        !material_valid(material) || (material.material != NO_MATERIAL && style.fill.kind == PaintKind::None) ||
        !std::all_of(fields.begin(), fields.end(), field_valid)) {
        ++rejected_;
        return false;
    }
    if (shape_count_ == shapes_.size() || fields.size() > cells_.size() - cell_count_ ||
        !material_fits(material, shape_count_, params_)) {
        ++dropped_;
        return false;
    }
    const std::span<FieldCell> cells = cells_.subspan(cell_count_, fields.size());
    std::transform(fields.begin(), fields.end(), cells.begin(),
                   [&](const Field& f) { return field_cell(f, 1 / place.scale); });
    const ShapeInstance shape = instance_of(cells, cell_count_, place, style);
    if (!all_finite(shape.bounds)) {
        ++rejected_;
        return false;
    }
    const uint32_t texture = style.fill.kind == PaintKind::Texture ? style.fill.texture : ANY_TEXTURE;
    if (!draws.push(DrawKind::Fields, layer, {shape_count_, 1, texture, material.material, shape_count_})) return false;
    if (material.material != NO_MATERIAL) params_[shape_count_] = material.params;
    shapes_[shape_count_++] = shape;
    cell_count_ += static_cast<uint32_t>(fields.size());
    return true;
}

bool FieldList::push(DrawList& draws, int16_t layer, const Field& field, const ShapePlace& place,
                     const ShapeStyle& style, const ShapeMaterial& material) {
    return push(draws, layer, std::span(&field, 1), place, style, material);
}

} // namespace render
