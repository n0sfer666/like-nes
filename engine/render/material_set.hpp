#pragma once
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <vector>

#include "material_table.hpp"
#include "quad_types.hpp"

namespace render {

constexpr uint8_t AUX_BINDING = 1;

struct MaterialTexture {
    uint64_t guid = 0;
    const uint8_t* rgba = nullptr;
    uint32_t width = 0, height = 0;
    bool data = false;
};

struct MaterialSource {
    const mat::Table* table = nullptr;
    const char* wgsl = nullptr;
    std::span<const MaterialTexture> textures;
};

class MaterialSet {
public:
    uint32_t count() const { return table_.count(); }
    std::optional<uint32_t> find(const char* material) const;
    std::optional<uint32_t> slot(uint32_t material, const char* param) const;
    QuadParams defaults(uint32_t material) const;

private:
    friend class QuadMaterials;
    std::optional<uint32_t> row_of(uint32_t material) const;

    std::shared_ptr<const std::vector<uint8_t>> bytes_;
    mat::Table table_;
    uint32_t first_ = 0;
};

} // namespace render
