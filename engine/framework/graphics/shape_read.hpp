#pragma once
#include <cstddef>
#include <cstdint>
#include <span>

#include "section_open.hpp"
#include "shape_format.hpp"

namespace framework::graphics {

inline constexpr uint32_t NO_SHAPE = 0xffffffffu;

struct ShapeView {
    const ShapeRow* row = nullptr;
    std::span<const ShapeVertex> vertices;
    std::span<const uint16_t> indices;
    uint32_t first_vertex = 0;
    uint32_t first_index = 0;
};

class ShapeTable {
public:
    bool open(const void* data, std::size_t size);
    bool valid() const { return view_.header != nullptr; }
    uint32_t count() const { return valid() ? view_.header->count : 0; }
    const char* name(uint32_t index) const;
    ShapeView shape(uint32_t index) const;
    uint32_t index_of(const char* name) const;
    ShapeView find(const char* name) const;
    std::span<const ShapeVertex> vertices() const { return vertices_; }
    std::span<const uint16_t> indices() const { return indices_; }

private:
    core::SectionView view_;
    const ShapeRow* rows_ = nullptr;
    std::span<const ShapeVertex> vertices_;
    std::span<const uint16_t> indices_;
};

bool shape_mesh_ok(const ShapeRow& row, std::span<const ShapeVertex> vertices, std::span<const uint16_t> indices);

} // namespace framework::graphics
