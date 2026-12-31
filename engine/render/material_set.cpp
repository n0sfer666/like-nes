#include "material_set.hpp"

#include "material_rows.hpp"

namespace render {

uint32_t MaterialSet::count() const { return rows_ ? rows_->table.count() : 0; }

std::optional<uint32_t> MaterialSet::row_of(uint32_t material) const {
    if (!rows_ || material < rows_->first || material - rows_->first >= rows_->table.count())
        return std::nullopt;
    return material - rows_->first;
}

std::optional<uint32_t> MaterialSet::find(const char* material) const {
    if (!rows_ || material == nullptr) return std::nullopt;
    const uint32_t row = rows_->table.find(material);
    if (row >= rows_->table.count()) return std::nullopt;
    return rows_->first + row;
}

std::optional<uint32_t> MaterialSet::slot(uint32_t material, const char* param) const {
    const std::optional<uint32_t> row = row_of(material);
    if (!row || param == nullptr) return std::nullopt;
    const int32_t slot = rows_->table.slot_of(*row, param);
    if (slot < 0) return std::nullopt;
    return static_cast<uint32_t>(slot);
}

QuadParams MaterialSet::defaults(uint32_t material) const {
    QuadParams out;
    if (const std::optional<uint32_t> row = row_of(material)) rows_->table.resolve(*row, out.value);
    return out;
}

bool MaterialSet::shapes(uint32_t material) const {
    const std::optional<uint32_t> row = row_of(material);
    return row && rows_->table.shapes(*row);
}

} // namespace render
