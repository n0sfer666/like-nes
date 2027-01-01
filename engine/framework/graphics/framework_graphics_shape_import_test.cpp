#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "hash_mix.hpp"
#include "shape_import.hpp"
#include "shape_read.hpp"

using namespace framework::graphics;

namespace {

constexpr uint64_t GOLDEN = 0x042fad84d2a668d1;

int failures = 0;
int cases = 0;

void check(bool ok, const std::string& what) {
    ++cases;
    if (ok) return;
    std::printf("  FAIL: %s\n", what.c_str());
    ++failures;
}

std::string book() {
    return "scale|0.5|4\n"
           "shape|square|nonzero\n"
           "path|M 10 20 H 30 V 40 H 10 Z\n"
           "shape|ring|evenodd # a disc with a hole\n"
           "path|M50 0C77.614 0 100 22.386 100 50 100 77.614 77.614 100 50 100 22.386 100 0 77.614 0 50 0 22.386 "
           "22.386 0 50 0Z\n"
           "path|M50,25C63.807,25,75,36.193,75,50C75,63.807,63.807,75,50,75C36.193,75,25,63.807,25,50"
           "C25,36.193,36.193,25,50,25Z\n"
           "shape|star|nonzero\n"
           "path|M 50 -5e1 L 79.4 40.5 2.4 -15.5 97.6 -15.5 20.6 40.5 Z M 200 0 Q 260 -.5 +260 60 Q 200 60 200 0 Z\n"
           "shape|worn|nonzero\n"
           "path|M0.1 0H29.9L30 .1V19.9L29.9 20H.1L0 19.9V.1Z M40 0L70 -11V11.3L40 .3Z M0 30H39.98L40 30.02V31.6H0Z\n";
}

bool bake(const std::string& text, std::vector<ShapeSrc>& out, std::string& error) {
    out.clear();
    std::vector<RecipeSrc> recipes;
    std::vector<RibbonSrc> ribbons;
    return import_shapes("art/a.shape", text, out, recipes, ribbons, error);
}

double area(const ShapeSrc& s) {
    double sum = 0;
    for (std::size_t t = 0; t < s.indices.size(); t += 3) {
        const ShapeVertex& a = s.vertices[s.indices[t]];
        const ShapeVertex& b = s.vertices[s.indices[t + 1]];
        const ShapeVertex& c = s.vertices[s.indices[t + 2]];
        sum += (double{b.x} - double{a.x}) * (double{c.y} - double{a.y}) -
               (double{b.y} - double{a.y}) * (double{c.x} - double{a.x});
    }
    return sum / 2;
}

void square(const ShapeSrc& s) {
    check(s.name == "square" && s.min_x == 10 && s.min_y == 20 && s.max_x == 30 && s.max_y == 40, "square bounds");
    check(s.min_scale == 0.5f && s.max_scale == 4.0f, "the declared scales reach the shape");
    check(s.points_drawn == 4 && s.points_kept == 4, "square keeps its four points");
    check(area(s) == 400, "square area is exact");
    const bool deep = std::ranges::any_of(s.vertices, [](const ShapeVertex& v) {
        return v.x == 11 && v.y == 21 && std::abs(v.depth - 1.0f) < 0.001f;
    });
    check(deep, "the rim is half a pixel wide at the smallest scale: one unit at 0.5");
    const auto corner = std::ranges::count_if(s.vertices, [](const ShapeVertex& v) {
        return v.x == 10 && v.y == 20 && (v.out_x != 0 || v.out_y != 0);
    });
    check(corner == 5, "a right angle gets a fan of five outward directions, got " + std::to_string(corner));
}

void curves(const ShapeSrc& s) {
    double worst = 0;
    for (const ShapeVertex& v : s.vertices) {
        if (v.depth > 0) continue;
        const double r = std::hypot(double{v.x} - 50, double{v.y} - 50);
        worst = std::max(worst, std::min(std::abs(r - 50), std::abs(r - 25)));
    }
    check(worst < 0.04, "contour vertices stay on the circles, off by " + std::to_string(worst));
    const double ideal = 3.14159265358979 * (2500 - 625);
    check(std::abs(area(s) - ideal) < 471.3 * 0.025, "the flattened ring is within the tolerance of the drawn one, off by " +
                                                       std::to_string(std::abs(area(s) - ideal)));
    check(s.points_kept <= s.points_drawn && s.points_kept > 200 && s.points_kept < 400,
          "a circle of 200 pixels takes a hundred odd points: " + std::to_string(s.points_kept));
}

void simplified() {
    std::vector<ShapeSrc> shapes;
    std::string error;
    check(bake("scale|1|1\nshape|a|nonzero\npath|M0 0H3H6V5.02H10V0V9L5 9.03 0 9Z\n", shapes, error), error);
    if (shapes.size() != 1) return;
    check(shapes[0].points_drawn == 9 && shapes[0].points_kept == 7,
          "points closer to the line than the tolerance go: " + std::to_string(shapes[0].points_kept));
}

void baked() {
    std::vector<ShapeSrc> shapes;
    std::string error;
    check(bake(book(), shapes, error), "the book bakes: " + error);
    if (shapes.size() != 4) return check(false, "four shapes");
    square(shapes[0]);
    curves(shapes[1]);
    std::vector<uint8_t> bytes, again;
    check(bake_shapes(shapes, bytes, error), "the section bakes: " + error);
    std::vector<ShapeSrc> second;
    check(bake(book(), second, error) && bake_shapes(second, again, error) && bytes == again, "a second bake is equal");
    ShapeTable t;
    check(t.open(bytes.data(), bytes.size()) && t.count() == 4, "the section opens with four shapes");
    const ShapeView v = t.find("ring");
    check(v.row != nullptr && v.vertices.size() == shapes[1].vertices.size() &&
              v.first_vertex == shapes[0].vertices.size() && v.first_index == shapes[0].indices.size(),
          "ring is found after the square in the shared arrays");
    check(v.row != nullptr && std::ranges::equal(v.indices, shapes[1].indices), "ring indices survive the bake");
    check(t.index_of("ring") < t.count() && t.shape(t.index_of("ring")).row == v.row &&
              t.index_of("nobody") == NO_SHAPE && t.index_of(nullptr) == NO_SHAPE,
          "a name gives the number of its shape");
    check(t.find("nobody").row == nullptr && t.find(nullptr).row == nullptr && t.shape(4).row == nullptr,
          "an unknown shape is an empty view");
    uint64_t hash = framework::physics::FNV_OFFSET;
    framework::physics::mix_bytes(hash, bytes.data(), bytes.size());
    std::printf("  shapes section: %zu bytes, hash = 0x%016llx\n", bytes.size(), static_cast<unsigned long long>(hash));
    check(hash == GOLDEN, "golden hash of the shapes section");
}

void spoiled() {
    std::vector<ShapeSrc> shapes;
    std::string error;
    std::vector<uint8_t> good;
    if (!bake(book(), shapes, error) || !bake_shapes(shapes, good, error)) return check(false, error);
    ShapeTable t;
    if (!t.open(good.data(), good.size())) return check(false, "the sound section opens");
    const ShapeRow first = *t.shape(0).row;
    for (std::size_t size = 0; size < good.size(); size += 7)
        if (t.open(good.data(), size)) check(false, "a section cut to " + std::to_string(size) + " bytes opens");
    const auto broken = [&](const std::string& what, std::size_t row, auto change) {
        std::vector<uint8_t> bytes = good;
        const std::size_t at = sizeof(framework::core::SectionHeader) + row * sizeof(ShapeRow);
        if (bytes.size() < at + sizeof(ShapeRow)) return check(false, what);
        ShapeRow r;
        std::memcpy(&r, bytes.data() + at, sizeof(r));
        change(r);
        std::memcpy(bytes.data() + at, &r, sizeof(r));
        check(!t.open(bytes.data(), bytes.size()), what);
    };
    broken("two rows with one name open", 1, [&](ShapeRow& r) { r.name_offset = first.name_offset; });
    broken("a name read from the middle opens", 1, [](ShapeRow& r) { r.name_offset += 1; });
    broken("a row pointing at the vertices of another opens", 1, [&](ShapeRow& r) { r.vertex_offset = first.vertex_offset; });
    broken("a row pointing at the indices of another opens", 1, [&](ShapeRow& r) { r.index_offset = first.index_offset; });
    broken("a row one vertex short opens", 0, [](ShapeRow& r) { r.vertex_count -= 1; });
    const auto spoil = [&](const std::string& what, auto change) {
        ShapeSrc s = shapes[0];
        change(s);
        std::vector<uint8_t> out;
        check(!bake_shapes({&s, 1}, out, error), what);
    };
    spoil("an index past the vertices", [](ShapeSrc& s) { s.indices[4] = static_cast<uint16_t>(s.vertices.size()); });
    spoil("a partial triangle", [](ShapeSrc& s) { s.indices.pop_back(); });
    spoil("a rim longer than the mesh", [](ShapeSrc& s) { s.rim_index_count += 3000; });
    spoil("a vertex out of bounds", [](ShapeSrc& s) { s.vertices[0].x = 9; });
    spoil("a vertex that is not a number", [](ShapeSrc& s) { s.vertices[0].y = std::nanf(""); });
    spoil("a negative depth", [](ShapeSrc& s) { s.vertices.back().depth = -1; });
    spoil("no thickness", [](ShapeSrc& s) { s.vertices[0].thick = 0; });
    spoil("an inner vertex pushed outwards", [](ShapeSrc& s) { s.vertices.back().out_x = 5; });
    spoil("scales out of order", [](ShapeSrc& s) { s.max_scale = 0.1f; });
    spoil("a bad name", [](ShapeSrc& s) { s.name = "a b"; });
    const std::vector<ShapeSrc> twins{shapes[0], shapes[0]};
    std::vector<uint8_t> out;
    check(!bake_shapes(twins, out, error) && error == "shape 'square' is declared twice", "twins: " + error);
    check(!bake_shapes({}, out, error), "an empty table");
}

} // namespace

int main() {
    baked();
    simplified();
    spoiled();
    std::printf("graphics-shape-import: %s - %d cases\n", failures == 0 ? "PASS" : "FAIL", cases);
    return failures == 0 ? 0 : 1;
}
