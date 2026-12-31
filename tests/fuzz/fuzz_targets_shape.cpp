#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "fuzz_target.hpp"
#include "recipe_read.hpp"
#include "shape_import.hpp"
#include "shape_read.hpp"

namespace fuzz {
namespace {

namespace gr = framework::graphics;

constexpr std::string_view TEXT = "scale|0.5|4\n"
                                  "recipe|steel|gradient|0,0|a0b0c0|0.5,1|304050ff\n"
                                  "material|frost\n"
                                  "recipe|bark|texture|wood|0,0,16,8|0.25,0,0.5,1|ffffff80\n"
                                  "edge|hard\n"
                                  "recipe|plain|solid|ff8000\n"
                                  "shape|star|nonzero|steel\n"
                                  "path|M 50 -5e1 L 79.4 40.5 2.4 -15.5 97.6 -15.5 20.6 40.5 Z\n"
                                  "shape|ring|evenodd\n"
                                  "path|M0 0H20V20H0Z M5,5 C5 9 9 15 15 15 Q 15 5 5 5Z\n";

struct Imported {
    std::vector<uint8_t> shapes, recipes;
};

bool import(std::string_view text, Imported& out) {
    std::vector<gr::ShapeSrc> shapes;
    std::vector<gr::RecipeSrc> recipes;
    std::string error;
    if (!gr::import_shapes("fuzz.shape", text, shapes, recipes, error)) return false;
    if (!shapes.empty() && !gr::bake_shapes(shapes, out.shapes, error, recipes)) return false;
    return recipes.empty() || gr::bake_recipes(recipes, out.recipes, error);
}

std::vector<uint8_t> seed_section() {
    Imported out;
    import(TEXT, out);
    return out.shapes;
}

std::vector<uint8_t> seed_recipes() {
    Imported out;
    import(TEXT, out);
    return out.recipes;
}

std::vector<uint8_t> seed_text() { return {TEXT.begin(), TEXT.end()}; }

bool read_section(const uint8_t* data, std::size_t size) {
    gr::ShapeTable t;
    if (!t.open(data, size)) return false;
    for (uint32_t i = 0; i < t.count(); ++i) {
        consume_str(t.name(i));
        const gr::ShapeView v = t.shape(i);
        consume(t.find(t.name(i)).row != nullptr);
        for (const uint16_t at : v.indices) {
            const gr::ShapeVertex& p = v.vertices[at];
            consume(t.vertices()[v.first_vertex + at].out_x == p.out_x);
            consume(p.depth > p.thick);
        }
    }
    return true;
}

bool read_recipes(const uint8_t* data, std::size_t size) {
    gr::RecipeTable t;
    if (!t.open(data, size)) return false;
    for (uint32_t i = 0; i < t.count(); ++i) {
        consume_str(t.name(i));
        consume_str(t.texture(i));
        consume_str(t.material(i));
        consume(t.index_of(t.name(i)) == i && t.row(i)->soft != 0);
    }
    return true;
}

bool read_text(const uint8_t* data, std::size_t size) {
    Imported out;
    if (!import({reinterpret_cast<const char*>(data), size}, out)) return false;
    return (out.shapes.empty() || read_section(out.shapes.data(), out.shapes.size())) &&
           (out.recipes.empty() || read_recipes(out.recipes.data(), out.recipes.size()));
}

const Target TARGETS[] = {{"shape-section", seed_section, read_section},
                          {"recipe-section", seed_recipes, read_recipes},
                          {"shape-text", seed_text, read_text}};

} // namespace

const Target* shape_targets(std::size_t* count) {
    *count = sizeof TARGETS / sizeof TARGETS[0];
    return TARGETS;
}

} // namespace fuzz
