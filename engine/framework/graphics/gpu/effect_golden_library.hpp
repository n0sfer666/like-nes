#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "material_table.hpp"

namespace effect_golden {

struct Library {
    std::string wgsl;
    std::vector<uint8_t> bytes;
    mat::Table table;
};

bool load(const std::string& dir, Library& out);
bool load_reversed(const std::string& dir, Library& out);
bool load_unmarked(const std::string& dir, Library& out);
bool load_mixed(const std::string& dir, Library& out);
void spoil(Library& library);

} // namespace effect_golden
