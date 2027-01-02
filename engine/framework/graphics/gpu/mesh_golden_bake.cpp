#include <cstdio>
#include <cstring>
#include <vector>

#include "mesh_golden.hpp"
#include "shape_import.hpp"

namespace mesh_golden {

bool expect(bool ok, const char* what) {
    if (!ok) std::printf("mesh-golden: FAIL: %s\n", what);
    return ok;
}

bool bake(const std::string& book, Baked& out) {
    std::vector<framework::graphics::ShapeSrc> shapes;
    std::vector<framework::graphics::RecipeSrc> recipes;
    std::vector<framework::graphics::RibbonSrc> ribbons;
    std::vector<uint8_t> section;
    std::string error;
    if (!framework::graphics::import_shapes("sheet.shape", book, shapes, recipes, ribbons, error) ||
        !framework::graphics::bake_shapes(shapes, section, error)) {
        std::printf("mesh-golden: %s\n", error.c_str());
        return false;
    }
    out.bytes.assign(section.size() / 8 + 1, 0);
    std::memcpy(out.bytes.data(), section.data(), section.size());
    return out.table.open(out.bytes.data(), section.size());
}

} // namespace mesh_golden
