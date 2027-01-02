#include <algorithm>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "hash_mix.hpp"
#include "recipe_read.hpp"
#include "shape_import.hpp"
#include "shape_read.hpp"

using namespace framework::graphics;

namespace {

constexpr uint64_t GOLDEN = 0xb79b5ac07e9666b4;

int failures = 0;
int cases = 0;

void check(bool ok, const std::string& what) {
    ++cases;
    if (ok) return;
    std::printf("  FAIL: %s\n", what.c_str());
    ++failures;
}

const char* const BOOK = "recipe|steel|gradient|0,0|c0d0e0|0.25,1|20304080\nedge|hard\n"
                         "scale|1|2\n"
                         "shape|hull|evenodd|bark\npath|M0 0H8V8H0Z\n"
                         "recipe|bark | texture | wood | 0,1.5,16,8 | 0,0.5,1,0.5 | FFffFFff # planks\nmaterial|glow\n"
                         "shape|leaf|nonzero\npath|M0 0H8V8Z\n"
                         "recipe|plain|solid|102030\nmaterial|glow\nedge|soft\n";

struct Baked {
    std::vector<ShapeSrc> shapes;
    std::vector<RecipeSrc> recipes;
    std::vector<RibbonSrc> ribbons;
    std::vector<uint8_t> shape_bytes, recipe_bytes;
};

bool bake(Baked& out) {
    std::string error;
    const bool ok = import_shapes("a.shape", BOOK, out.shapes, out.recipes, out.ribbons, error) &&
                    bake_shapes(out.shapes, out.shape_bytes, error, out.recipes) &&
                    bake_recipes(out.recipes, out.recipe_bytes, error);
    check(ok, "the book bakes: " + error);
    return ok;
}

bool same(const float (&row)[4], std::initializer_list<float> want) { return std::ranges::equal(row, want); }

void rows(const RecipeTable& t) {
    const RecipeRow& steel = *t.row(0);
    const RecipeRow& bark = *t.row(1);
    const RecipeRow& plain = *t.row(2);
    check(steel.paint == static_cast<uint32_t>(RecipePaint::Gradient) && same(steel.axis, {0, 0, 0.25f, 1}) &&
              steel.rgba == 0xc0d0e0ff && steel.rgba_end == 0x20304080 && steel.soft == 0,
          "a gradient keeps its axis, colours and edge");
    check(bark.paint == static_cast<uint32_t>(RecipePaint::Texture) && same(bark.axis, {0, 0.5f, 1, 0.5f}) &&
              same(bark.texels, {0, 1.5f, 16, 8}) && bark.rgba == 0xffffffff && bark.soft == 1,
          "a texture keeps its rectangles and is soft unless told otherwise");
    check(plain.paint == static_cast<uint32_t>(RecipePaint::Solid) && plain.rgba == 0x102030ff && plain.soft == 1,
          "a solid paint is opaque without an alpha");
    check(std::string(t.name(1)) == "bark" && std::string(t.texture(1)) == "wood" && std::string(t.material(1)) == "glow" &&
              std::string(t.texture(0)).empty() && std::string(t.material(0)).empty(),
          "names are kept, an absent one is empty");
    check(t.index_of("plain") == 2 && t.index_of("nobody") == NO_RECIPE && t.index_of(nullptr) == NO_RECIPE &&
              t.row(3) == nullptr && std::string(t.name(3)).empty(),
          "an unknown recipe is no recipe");
}

void baked() {
    Baked b, again;
    if (!bake(b) || !bake(again)) return;
    check(b.recipe_bytes == again.recipe_bytes && b.shape_bytes == again.shape_bytes, "a second bake is equal");
    RecipeTable t;
    ShapeTable shapes;
    if (!t.open(b.recipe_bytes.data(), b.recipe_bytes.size()) || t.count() != 3) return check(false, "three recipes open");
    rows(t);
    check(shapes.open(b.shape_bytes.data(), b.shape_bytes.size()) && shapes.find("hull").row->recipe == 1 &&
              shapes.find("leaf").row->recipe == NO_RECIPE,
          "a shape names a recipe declared below it, or none");
    std::vector<uint8_t> out;
    std::string error;
    check(!bake_shapes(b.shapes, out, error) && error == "shape 'hull' names recipe 'bark', which no .shape file declares", error);
    uint64_t hash = framework::physics::FNV_OFFSET;
    framework::physics::mix_bytes(hash, b.recipe_bytes.data(), b.recipe_bytes.size());
    std::printf("  recipes section: %zu bytes, hash = 0x%016llx\n", b.recipe_bytes.size(),
                static_cast<unsigned long long>(hash));
    check(hash == GOLDEN, "golden hash of the recipes section");
}

void spoiled() {
    Baked b;
    if (!bake(b)) return;
    RecipeTable t;
    const std::vector<uint8_t>& good = b.recipe_bytes;
    for (std::size_t size = 0; size < good.size(); ++size)
        if (t.open(good.data(), size)) check(false, "a section cut to " + std::to_string(size) + " bytes opens");
    const auto broken = [&](const std::string& what, std::size_t row, auto change) {
        std::vector<uint8_t> bytes = good;
        const std::size_t at = sizeof(framework::core::SectionHeader) + row * sizeof(RecipeRow);
        if (bytes.size() < at + sizeof(RecipeRow)) return check(false, what);
        RecipeRow r;
        std::memcpy(&r, bytes.data() + at, sizeof(r));
        change(r);
        std::memcpy(bytes.data() + at, &r, sizeof(r));
        check(!t.open(bytes.data(), bytes.size()) && !t.valid() && t.count() == 0, what);
    };
    if (!t.open(good.data(), good.size())) return check(false, "the sound section opens");
    const uint32_t first = t.row(0)->name_offset;
    broken("two recipes with one name open", 1, [&](RecipeRow& r) { r.name_offset = first; });
    broken("a name read from the middle opens", 1, [](RecipeRow& r) { r.name_offset += 1; });
    broken("a texture read from the middle opens", 1, [](RecipeRow& r) { r.texture_offset += 1; });
    broken("a texture paint without a texture opens", 1, [](RecipeRow& r) { r.texture_offset = 0; });
    broken("a gradient with a texture opens", 0, [&](RecipeRow& r) { r.texture_offset = first; });
    broken("a material past the names opens", 2, [](RecipeRow& r) { r.material_offset = 0x7fffffff; });
    broken("an unknown paint opens", 2, [](RecipeRow& r) { r.paint = 4; });
    broken("an unknown edge opens", 2, [](RecipeRow& r) { r.soft = 2; });
    broken("a solid paint of two colours opens", 2, [](RecipeRow& r) { r.rgba_end ^= 1; });
    broken("a solid paint with an axis opens", 2, [](RecipeRow& r) { r.axis[3] = 1; });
    broken("a gradient past the box opens", 0, [](RecipeRow& r) { r.axis[3] = 1.5f; });
    broken("a gradient of no length opens", 0, [](RecipeRow& r) { r.axis[2] = r.axis[3] = 0; });
    broken("a gradient with texels opens", 0, [](RecipeRow& r) { r.texels[2] = 1; });
    broken("a texture of two colours opens", 1, [](RecipeRow& r) { r.rgba_end ^= 1; });
    broken("a texture over nothing opens", 1, [](RecipeRow& r) { r.axis[2] = 0; });
    broken("a texture under one texel opens", 1, [](RecipeRow& r) { r.texels[3] = 0.5f; });
    broken("a texture past any image opens", 1, [](RecipeRow& r) { r.texels[0] = 40000; });
    broken("an axis that is not a number opens", 0, [](RecipeRow& r) { std::memset(&r.axis[1], 0xff, 4); });
}

} // namespace

int main() {
    baked();
    spoiled();
    std::printf("graphics-recipe: %s - %d cases\n", failures == 0 ? "PASS" : "FAIL", cases);
    return failures == 0 ? 0 : 1;
}
