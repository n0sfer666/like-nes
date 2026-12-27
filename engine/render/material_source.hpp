#pragma once
#include <cstdint>
#include <span>

#include "material_table.hpp"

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

} // namespace render
