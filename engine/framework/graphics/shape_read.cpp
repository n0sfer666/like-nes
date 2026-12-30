#include "shape_read.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <set>

#include "section_names.hpp"

namespace framework::graphics {
namespace {

bool within(float v, float low, float high) { return v >= low && v <= high; }

bool row_ok(const ShapeRow& r) {
    for (const float v : {r.min_x, r.min_y, r.max_x, r.max_y, r.min_scale, r.max_scale})
        if (!std::isfinite(v)) return false;
    if (!(r.min_x < r.max_x) || !(r.min_y < r.max_y)) return false;
    if (!(r.min_scale > 0) || !(r.min_scale <= r.max_scale)) return false;
    return r.vertex_count >= 3 && r.vertex_count <= MAX_SHAPE_VERTICES && r.index_count >= 3 &&
           r.index_count <= MAX_SHAPE_INDICES && r.index_count % 3 == 0 && r.rim_index_count % 3 == 0 &&
           r.rim_index_count <= r.index_count;
}

} // namespace

bool shape_mesh_ok(const ShapeRow& r, std::span<const ShapeVertex> vertices, std::span<const uint16_t> indices) {
    if (!row_ok(r) || vertices.size() != r.vertex_count || indices.size() != r.index_count) return false;
    for (const ShapeVertex& v : vertices) {
        if (!within(v.x, r.min_x, r.max_x) || !within(v.y, r.min_y, r.max_y)) return false;
        if (!std::isfinite(v.depth) || !std::isfinite(v.thick) || v.depth < 0 || !(v.thick > 0)) return false;
        if (v.depth > 0 && (v.out_x != 0 || v.out_y != 0)) return false;
    }
    return std::ranges::all_of(indices, [&](uint16_t i) { return i < r.vertex_count; });
}

bool ShapeTable::open(const void* data, std::size_t size) {
    *this = ShapeTable{};
    core::SectionView v;
    if (!core::open_section(data, size, SHAPE_MAGIC, SHAPE_VERSION, sizeof(ShapeRow), alignof(ShapeRow), v))
        return false;
    if (v.header->count == 0) return false;
    const std::span<const ShapeRow> rows = v.at<ShapeRow>(v.header->rows_offset, v.header->count);
    core::SectionNameRanks ranks;
    if (!core::section_name_ranks(v, ranks)) return false;
    std::set<std::size_t> taken;
    uint64_t vertices = 0;
    uint64_t indices = 0;
    for (const ShapeRow& r : rows) {
        std::span<const ShapeVertex> mesh;
        std::span<const uint16_t> order;
        const auto name = ranks.find(r.name_offset);
        if (name == ranks.end() || !taken.insert(name->second).second) return false;
        if (!v.take(r.vertex_offset, r.vertex_count, mesh) || !v.take(r.index_offset, r.index_count, order))
            return false;
        if (r.vertex_offset != rows[0].vertex_offset + vertices * sizeof(ShapeVertex) ||
            r.index_offset != rows[0].index_offset + indices * sizeof(uint16_t))
            return false;
        if (!shape_mesh_ok(r, mesh, order)) return false;
        vertices += r.vertex_count;
        indices += r.index_count;
    }
    view_ = v;
    rows_ = rows.data();
    vertices_ = v.at<ShapeVertex>(rows[0].vertex_offset, static_cast<uint32_t>(vertices));
    indices_ = v.at<uint16_t>(rows[0].index_offset, static_cast<uint32_t>(indices));
    return true;
}

const char* ShapeTable::name(uint32_t index) const {
    return index < count() ? view_.strings + rows_[index].name_offset : "";
}

ShapeView ShapeTable::shape(uint32_t index) const {
    if (index >= count()) return {};
    const ShapeRow& r = rows_[index];
    const auto first_vertex =
        static_cast<uint32_t>((r.vertex_offset - rows_[0].vertex_offset) / sizeof(ShapeVertex));
    const auto first_index = static_cast<uint32_t>((r.index_offset - rows_[0].index_offset) / sizeof(uint16_t));
    return {&r, vertices_.subspan(first_vertex, r.vertex_count), indices_.subspan(first_index, r.index_count),
            first_vertex, first_index};
}

uint32_t ShapeTable::index_of(const char* wanted) const {
    if (wanted == nullptr) return NO_SHAPE;
    for (uint32_t i = 0; i < count(); ++i)
        if (std::strcmp(name(i), wanted) == 0) return i;
    return NO_SHAPE;
}

ShapeView ShapeTable::find(const char* wanted) const { return shape(index_of(wanted)); }

} // namespace framework::graphics
