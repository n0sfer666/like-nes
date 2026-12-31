#pragma once
#include <cstdint>
#include <memory>
#include <optional>

#include "quad_types.hpp"

namespace render {

struct MaterialRows;

class MaterialSet {
public:
    uint32_t count() const;
    std::optional<uint32_t> find(const char* material) const;
    std::optional<uint32_t> slot(uint32_t material, const char* param) const;
    QuadParams defaults(uint32_t material) const;
    bool shapes(uint32_t material) const;

private:
    friend class QuadMaterials;
    std::optional<uint32_t> row_of(uint32_t material) const;

    std::shared_ptr<const MaterialRows> rows_;
};

} // namespace render
