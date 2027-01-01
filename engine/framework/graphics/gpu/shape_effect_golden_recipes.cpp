#include <cstdio>
#include <cstring>
#include <string>

#include "field_make.hpp"
#include "material_source.hpp"
#include "recipe_book.hpp"
#include "shape_effect_golden.hpp"
#include "shape_import.hpp"

namespace shape_effect_golden {
namespace {

namespace gr = framework::graphics;

constexpr const char* BOX = "path|M-16 -10H16V10H-16Z\n";

struct Section {
    std::vector<uint64_t> bytes;
    void take(const std::vector<uint8_t>& from) {
        bytes.assign(from.size() / 8 + 1, 0);
        std::memcpy(bytes.data(), from.data(), from.size());
    }
};

struct Book {
    Section shape_bytes, recipe_bytes;
    gr::ShapeTable shapes;
    gr::RecipeTable recipes;
};

bool read(const std::string& text, Book& out) {
    std::vector<gr::ShapeSrc> shapes;
    std::vector<gr::RecipeSrc> recipes;
    std::vector<gr::RibbonSrc> ribbons;
    std::vector<uint8_t> section;
    std::string error;
    if (!gr::import_shapes("look.shape", text, shapes, recipes, ribbons, error)) return expect(false, error.c_str());
    if (!gr::bake_shapes(shapes, section, error, recipes)) return expect(false, error.c_str());
    out.shape_bytes.take(section);
    if (!out.shapes.open(out.shape_bytes.bytes.data(), section.size())) return false;
    if (!gr::bake_recipes(recipes, section, error)) return expect(false, error.c_str());
    out.recipe_bytes.take(section);
    return out.recipes.open(out.recipe_bytes.bytes.data(), section.size());
}

bool refused(const std::string& recipe, const gr::RecipeSources& sources, const std::string& want) {
    Book book;
    gr::RecipeBook looks;
    std::string error;
    if (!read("scale|1|1\n" + recipe + "shape|a|evenodd|r\n" + BOX, book)) return false;
    if (looks.load(book.recipes, sources, error)) return expect(false, ("loaded: " + recipe).c_str());
    return expect(error == want, error.c_str());
}

bool same(GpuContext& gpu, mesh_golden::Stage& s, const gr::Look& look, const render::ShapePaint& fill,
          const render::ShapeMaterial& material, bool soft, const char* what) {
    std::vector<uint8_t> px[2];
    for (const bool by_recipe : {true, false}) {
        s.clear();
        const gr::Look l = by_recipe ? look : gr::Look{fill, material, soft};
        if (!expect(s.meshes.push(s.draws, 0, 0, {{24.3f, 24.4f}, {0.8f, 0.6f}}, l.fill, l.soft, l.material) &&
                        s.close(48, 48), what))
            return false;
        px[by_recipe ? 0 : 1] = picture(gpu, s, 48, 48);
    }
    return expect(!px[0].empty() && px[0] == px[1], what);
}

} // namespace

int check_recipes(GpuContext& gpu, const mesh_golden::Baked& baked) {
    mesh_golden::Stage s(8);
    render::MaterialSet set, none, plain, later;
    Library unmarked, green;
    if (!expect(open(s, gpu, baked, set) && bake_text("material | dye_red | fs_keep | alpha\n", unmarked) &&
                    s.quads.add_materials({&unmarked.table, EFFECTS, {}}, plain) &&
                    bake_text("material | dye_red | fs_dye | alpha | shapes\nparam | tint | color | raw | 0, 1, 0, 1\n", green) &&
                    s.quads.add_materials({&green.table, EFFECTS, {}}, later), "the stage of recipes is ready"))
        return 1;
    const gr::NamedTexture textures[] = {{"other", 7}, {"swatch", 0}};
    const render::MaterialSet* const sets[] = {nullptr, &none, &plain, &set, &later};
    Book book;
    if (!read(std::string("scale|0.5|8\nrecipe|sky|gradient|0,0|203040|0.5,1|ffe08080\nedge|hard\n"
                          "recipe|cloth|texture|swatch|1,1,2,3|0,0.25,0.5,0.75|ffa0ffc0\n"
                          "recipe|blood|solid|808080\nmaterial|dye_red\nshape|box|evenodd|cloth\n") + BOX, book))
        return 1;
    const gr::RecipeSources all{textures, sets, &book.shapes};
    gr::RecipeBook looks;
    std::string error;
    if (!expect(looks.load(book.recipes, all, error) && looks.count() == 3, "the recipes find what they name")) return 1;
    const render::FieldBounds box = gr::shape_box(*book.shapes.shape(0).row);
    bool ok = expect(book.shapes.shape(0).row->recipe == book.recipes.index_of("cloth"), "a shape carries its recipe");
    ok = expect(box.min_x == -16 && box.max_y == 10, "the box of a baked shape") && ok;
    const render::FieldBounds live = render::field_bounds(std::vector<render::Field>{render::field_rect({}, 16, 10)});
    ok = expect(live.min_x == box.min_x && live.min_y == box.min_y && live.max_x == box.max_x && live.max_y == box.max_y,
                "a live field has the same box") && ok;
    ok = same(gpu, s, looks.look(0, box), render::paint_gradient({-16, -10}, 0x203040ff, {0, 10}, 0xffe08080), {}, false,
              "a gradient recipe is the gradient over the box") && ok;
    ok = same(gpu, s, looks.look(1, live), render::paint_texture(0, -16, -5, 16, 15, 1, 1, 2, 3, 0xffa0ffc0), {}, true,
              "a texture recipe is the texture over its part of the box") && ok;
    ok = same(gpu, s, looks.look(2, box), render::paint_solid(0xff0000ff), {}, true, "a recipe brings its material") && ok;
    ok = same(gpu, s, looks.look(gr::NO_RECIPE, box), render::paint_solid(0xffffffff), {}, true,
              "a shape without a recipe is white") && ok;
    ok = refused("recipe|r|texture|paper|0,0,4,4|0,0,1,1|ffffff\n", all,
                 "recipe 'r': texture 'paper' is not among the given ones") && ok;
    ok = refused("recipe|r|solid|ffffff\nmaterial|frost\n", all,
                 "recipe 'r': material 'frost' is in none of the loaded sets") && ok;
    ok = refused("recipe|r|solid|ffffff\nmaterial|flat\n", all,
                 "recipe 'r': material 'flat' is not marked shapes in its .mat") && ok;
    Book other;
    ok = expect(read(std::string("scale|1|1\nrecipe|r|solid|ffffff\nshape|a|evenodd|r\n") + BOX, other), "a second book") && ok;
    ok = expect(!looks.load(other.recipes, all, error) && error == "shape 'box' names recipe 1 of 1" && looks.count() == 0,
                "shapes baked with other recipes are refused") && ok;
    return ok ? 0 : 1;
}

} // namespace shape_effect_golden
