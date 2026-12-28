#include "field_list.hpp"

#include <algorithm>
#include <cmath>

#include "field_shape.hpp"

namespace render {
namespace {

bool finite(std::span<const float> values) {
    return std::all_of(values.begin(), values.end(), [](float v) { return std::isfinite(v); });
}

bool place_valid(const ShapePlace& p) {
    const float values[] = {p.at.x, p.at.y, p.dir.x, p.dir.y, p.scale};
    return finite(values) && p.scale > 0 && unit_dir(p.dir);
}

bool paint_valid(const ShapePaint& p) {
    switch (p.kind) {
        case PaintKind::None:
        case PaintKind::Solid: return true;
        case PaintKind::Gradient:
            return finite(p.axis) && (p.axis[0] != p.axis[2] || p.axis[1] != p.axis[3]);
        case PaintKind::Texture:
            return finite(p.axis) && finite(p.texels) && p.axis[2] > 0 && p.axis[3] > 0 && p.texels[0] >= 0 &&
                   p.texels[1] >= 0 && p.texels[2] >= 1 && p.texels[3] >= 1 && p.texture != ANY_TEXTURE;
    }
    return false;
}

bool style_valid(const ShapeStyle& s) {
    const float values[] = {s.stroke, s.merge};
    return finite(values) && s.stroke >= 0 && s.merge >= 0 && paint_valid(s.fill) &&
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

FieldList::FieldList(std::span<FieldCell> cells, std::span<ShapeInstance> shapes)
    : cells_(cells), shapes_(shapes) {}

void FieldList::clear() { cell_count_ = shape_count_ = rejected_ = dropped_ = 0; }

bool FieldList::push(DrawList& draws, int16_t layer, std::span<const Field> fields, const ShapePlace& place,
                     const ShapeStyle& style) {
    if (fields.empty() || fields.size() > MAX_SHAPE_FIELDS || !place_valid(place) || !style_valid(style) ||
        !std::all_of(fields.begin(), fields.end(), field_valid)) {
        ++rejected_;
        return false;
    }
    if (shape_count_ == shapes_.size() || fields.size() > cells_.size() - cell_count_) {
        ++dropped_;
        return false;
    }
    const std::span<FieldCell> cells = cells_.subspan(cell_count_, fields.size());
    std::transform(fields.begin(), fields.end(), cells.begin(),
                   [&](const Field& f) { return field_cell(f, 1 / place.scale); });
    const ShapeInstance shape = instance_of(cells, cell_count_, place, style);
    if (!finite(shape.bounds)) {
        ++rejected_;
        return false;
    }
    const uint32_t texture = style.fill.kind == PaintKind::Texture ? style.fill.texture : ANY_TEXTURE;
    if (!draws.push(DrawKind::Fields, layer, {shape_count_, 1, texture})) return false;
    shapes_[shape_count_++] = shape;
    cell_count_ += static_cast<uint32_t>(fields.size());
    return true;
}

bool FieldList::push(DrawList& draws, int16_t layer, const Field& field, const ShapePlace& place,
                     const ShapeStyle& style) {
    return push(draws, layer, std::span(&field, 1), place, style);
}

} // namespace render
