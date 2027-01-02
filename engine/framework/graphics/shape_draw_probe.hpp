#pragma once
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

#include "shape_import.hpp"
#include "shape_mesh_probe.hpp"

namespace shape_probe {

inline int failures = 0;
inline int cases = 0;

inline void check(bool ok, const std::string& what) {
    ++cases;
    if (ok) return;
    std::printf("  FAIL: %s\n", what.c_str());
    ++failures;
}

inline ShapeSrc drawn(const std::string& name, const std::string& rule, const std::string& path, double area,
                      const std::string& scale = "0.5|4") {
    std::vector<ShapeSrc> out;
    std::string error;
    const std::string text = "scale|" + scale + "\nshape|" + name + "|" + rule + "\npath|" + path + "\n";
    std::vector<framework::graphics::RecipeSrc> recipes;
    std::vector<framework::graphics::RibbonSrc> ribbons;
    if (!import_shapes("a.shape", text, out, recipes, ribbons, error) || out.size() != 1) {
        check(false, name + ": " + error);
        return {};
    }
    const Mesh m(out[0]);
    double sum = 0;
    for (std::size_t t = 0; t < out[0].indices.size(); t += 3)
        sum += turn(Mesh::spot(m.at(t)), Mesh::spot(m.at(t + 1)), Mesh::spot(m.at(t + 2))) / 2;
    std::vector<Side> border = m.border;
    std::ranges::sort(border);
    check(m.upright && border == m.strips(), name + ": the triangles meet edge to edge");
    check(m.fits(), name + ": no circle inside is wider than the shape");
    check(std::abs(sum - area) < 0.01, name + ": area " + std::to_string(sum) + ", wanted " + std::to_string(area));
    return out[0];
}

inline bool inner(const ShapeSrc& s, float x, float y) {
    return std::ranges::any_of(s.vertices, [&](const ShapeVertex& v) {
        return v.depth > 0 && std::abs(v.x - x) < 0.01f && std::abs(v.y - y) < 0.01f;
    });
}

} // namespace shape_probe
