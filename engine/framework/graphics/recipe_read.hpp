#pragma once
#include <cstddef>
#include <cstdint>
#include <span>

#include "recipe_format.hpp"
#include "section_open.hpp"

namespace framework::graphics {

class RecipeTable {
public:
    bool open(const void* data, std::size_t size);
    bool valid() const { return view_.header != nullptr; }
    uint32_t count() const { return static_cast<uint32_t>(rows_.size()); }
    const RecipeRow* row(uint32_t index) const { return index < count() ? &rows_[index] : nullptr; }
    const char* name(uint32_t index) const;
    const char* texture(uint32_t index) const;
    const char* material(uint32_t index) const;
    uint32_t index_of(const char* name) const;

private:
    const char* text(uint32_t index, uint32_t RecipeRow::*offset) const;

    core::SectionView view_;
    std::span<const RecipeRow> rows_;
};

bool recipe_paint_ok(const RecipeRow& row);
bool recipe_ribbon_ok(const RecipeRibbon& ribbon);

} // namespace framework::graphics
