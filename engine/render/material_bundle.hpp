#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "bundle_view.hpp"
#include "material_source.hpp"

namespace render {

struct BundleMaterials {
    mat::Table table;
    const char* wgsl = nullptr;
    std::vector<MaterialTexture> textures;
};

bool same_use(const mat::Table& table, uint32_t row, const mat::TextureRow& wanted, bool data,
              std::string& error);

bool read_materials(const asset::BundleView& own, const asset::BundleView* library,
                    BundleMaterials& out, std::string& error);

} // namespace render
