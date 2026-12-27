#include "material_set.hpp"

namespace render {

std::optional<uint32_t> MaterialSet::row_of(uint32_t material) const {
    if (first_ == 0 || material < first_ || material - first_ >= table_.count())
        return std::nullopt;
    return material - first_;
}

std::optional<uint32_t> MaterialSet::find(const char* material) const {
    if (material == nullptr) return std::nullopt;
    const uint32_t row = table_.find(material);
    if (row >= table_.count()) return std::nullopt;
    return first_ + row;
}

std::optional<uint32_t> MaterialSet::slot(uint32_t material, const char* param) const {
    const std::optional<uint32_t> row = row_of(material);
    if (!row || param == nullptr) return std::nullopt;
    const int32_t slot = table_.slot_of(*row, param);
    if (slot < 0) return std::nullopt;
    return static_cast<uint32_t>(slot);
}

QuadParams MaterialSet::defaults(uint32_t material) const {
    QuadParams out;
    if (const std::optional<uint32_t> row = row_of(material)) table_.resolve(*row, out.value);
    return out;
}

} // namespace render
