#pragma once
#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "assetc_manifest.hpp"
#include "manifest_bake.hpp"
#include "shape_bake.hpp"

namespace asset::manifest {
struct Outlines {
    std::vector<framework::graphics::ShapeSrc> shapes;
    std::map<std::string, std::string> files;
    uint32_t line = 0;
};
bool gather_outlines(Bake& bake, const Record& record, const std::string& file, Outlines& out);
bool finish_outlines(Bake& bake, const Outlines& outlines);
}
