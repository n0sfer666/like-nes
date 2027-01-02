#pragma once
#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "assetc_manifest.hpp"
#include "manifest_bake.hpp"
#include "ribbon_bake.hpp"
#include "shape_bake.hpp"

namespace asset::manifest {
struct Outlines {
    std::vector<framework::graphics::ShapeSrc> shapes;
    std::vector<framework::graphics::RecipeSrc> recipes;
    std::vector<framework::graphics::RibbonSrc> ribbons;
    std::map<std::string, std::string> files;
    std::map<std::string, std::string> recipe_files;
    std::map<std::string, uint32_t> lines;
    uint32_t line = 0;
};
bool gather_outlines(Bake& bake, const Record& record, const std::string& file, Outlines& out);
bool finish_outlines(Bake& bake, const Outlines& outlines);
}
