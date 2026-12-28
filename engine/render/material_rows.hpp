#pragma once
#include <cstdint>
#include <vector>

#include "material_table.hpp"

namespace render {

struct MaterialRows {
    std::vector<uint8_t> bytes;
    mat::Table table;
    uint32_t first = 0;
};

} // namespace render
