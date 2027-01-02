#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "fuzz_target.hpp"
#include "recipe_read.hpp"
#include "ribbon_read.hpp"
#include "shape_import.hpp"
#include "shape_read.hpp"
#include "trim_bake.hpp"
#include "trim_read.hpp"

namespace fuzz {
namespace {

namespace gr = framework::graphics;

constexpr std::string_view TEXT = "scale|0.5|4\n"
                                  "recipe|steel|gradient|0,0|a0b0c0|0.5,1|304050ff\n"
                                  "material|frost\n"
                                  "recipe|bark|texture|wood|0,0,16,8|0.25,0,0.5,1|ffffff80\n"
                                  "edge|hard\n"
                                  "width|3\npattern|texture|6.5\n"
                                  "recipe|plain|solid|ff8000\n"
                                  "shape|star|nonzero|steel\n"
                                  "stroke|cord\n"
                                  "path|M 50 -5e1 L 79.4 40.5 2.4 -15.5 97.6 -15.5 20.6 40.5 Z\n"
                                  "shape|ring|evenodd\n"
                                  "path|M0 0H20V20H0Z M5,5 C5 9 9 15 15 15 Q 15 5 5 5Z\n"
                                  "recipe|cord|solid|806040\n"
                                  "width|2.5\njoin|miter|3\ncap|round\n"
                                  "profile|whole|0,0.25|0.5,1,ffcc00|1,0.25\n"
                                  "pattern|dash|0|4.5|-2\noverlap|once\n"
                                  "ribbon|rope|cord\n"
                                  "path|M0 0C10 0 10 20 20 20 M0 40H20V60Z\n";

struct Imported {
    std::vector<uint8_t> shapes, recipes, ribbons;
};

bool import(std::string_view text, Imported& out) {
    std::vector<gr::ShapeSrc> shapes;
    std::vector<gr::RecipeSrc> recipes;
    std::vector<gr::RibbonSrc> ribbons;
    std::string error;
    if (!gr::import_shapes("fuzz.shape", text, shapes, recipes, ribbons, error)) return false;
    if (!shapes.empty() && !gr::bake_shapes(shapes, out.shapes, error, recipes)) return false;
    if (!ribbons.empty() && !gr::bake_ribbons(ribbons, out.ribbons, error, recipes)) return false;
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

std::vector<uint8_t> seed_ribbons() {
    Imported out;
    import(TEXT, out);
    return out.ribbons;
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
        const gr::RecipeRibbon& line = t.row(i)->ribbon;
        consume(line.dash.length + line.dash.shift > line.dash.gap);
        consume(line.texture.along_path != 0 && line.texture.repeat > line.width);
        consume(line.once != 0);
        for (uint32_t s = 0; s < line.stop_count; ++s) consume(line.stops[s].width > line.width);
    }
    return true;
}

bool read_ribbons(const uint8_t* data, std::size_t size) {
    gr::RibbonTable t;
    if (!t.open(data, size)) return false;
    for (uint32_t i = 0; i < t.count(); ++i) {
        consume_str(t.name(i));
        const gr::RibbonView v = t.find(t.name(i));
        std::size_t first = 0;
        for (const gr::RibbonLine& line : v.lines) {
            for (const gr::RibbonDot& p : v.points.subspan(first, line.point_count)) consume(p.x > p.y);
            first += line.point_count;
        }
        consume(first == v.points.size());
    }
    return true;
}

std::vector<uint8_t> seed_trims() {
    constexpr uint32_t W = 40, H = 24;
    std::vector<uint8_t> px(W * H * 4, 0), out;
    for (uint32_t y = 0; y < H; ++y)
        for (uint32_t x = y; x < W - y; ++x) px[(y * W + x) * 4 + 3] = 255;
    std::vector<gr::TrimRow> rows;
    for (const gr::TrimCell& cell : {gr::TrimCell{0, 0, W, H}, gr::TrimCell{0, 0, 16, H}, gr::TrimCell{24, 0, 16, H}}) {
        gr::TrimRow row;
        gr::TrimCount count;
        if (!gr::trim_cell({px, W, H}, cell, row, count)) return {};
        row.texture_guid = 7;
        rows.push_back(row);
    }
    std::string error;
    gr::bake_trims(rows, out, error);
    return out;
}

bool read_trims(const uint8_t* data, std::size_t size) {
    gr::TrimTable t;
    if (!t.open(data, size)) return false;
    for (const gr::TrimRow& row : t.rows()) {
        consume(gr::trim_double_area(row) <= uint64_t{2} * gr::TRIM_TEXEL * gr::TRIM_TEXEL * row.w * row.h);
        consume(t.find(row.texture_guid, row.x, row.y, row.w, row.h) != gr::NO_TRIM);
        for (const gr::TrimPoint& p : row.points) consume(p.x <= row.w * gr::TRIM_TEXEL && p.y <= row.h * gr::TRIM_TEXEL);
    }
    return true;
}

bool read_text(const uint8_t* data, std::size_t size) {
    Imported out;
    if (!import({reinterpret_cast<const char*>(data), size}, out)) return false;
    return (out.shapes.empty() || read_section(out.shapes.data(), out.shapes.size())) &&
           (out.recipes.empty() || read_recipes(out.recipes.data(), out.recipes.size())) &&
           (out.ribbons.empty() || read_ribbons(out.ribbons.data(), out.ribbons.size()));
}

const Target TARGETS[] = {{"shape-section", seed_section, read_section},
                          {"recipe-section", seed_recipes, read_recipes},
                          {"ribbon-section", seed_ribbons, read_ribbons},
                          {"shape-text", seed_text, read_text},
                          {"trim-section", seed_trims, read_trims}};

} // namespace

const Target* shape_targets(std::size_t* count) {
    *count = sizeof TARGETS / sizeof TARGETS[0];
    return TARGETS;
}

} // namespace fuzz
