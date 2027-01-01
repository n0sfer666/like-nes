#include <cstdio>
#include <string>
#include <vector>

#include "shape_import.hpp"

using namespace framework::graphics;

namespace {

int failures = 0;
int cases = 0;

void check(bool ok, const std::string& what) {
    ++cases;
    if (ok) return;
    std::printf("  FAIL: %s\n", what.c_str());
    ++failures;
}

void refused(const std::string& text, const std::string& want) {
    std::vector<ShapeSrc> shapes;
    std::vector<RecipeSrc> recipes;
    std::vector<RibbonSrc> ribbons;
    std::string error;
    const bool ok = import_shapes("a.shape", text, shapes, recipes, ribbons, error);
    check(!ok && error == "a.shape:" + want, "wanted '" + want + "', got '" + (ok ? "a bake" : error) + "'");
}

void paint(const std::string& fields, const std::string& want) { refused("\nrecipe|r|" + fields + "\n", "2: " + want); }

void paints() {
    refused("recipe|r\n", "1: recipe takes a name and a paint: recipe|<name>|<solid, gradient or texture>|...");
    refused("recipe|a b|solid|ffffff\n", "1: recipe name 'a b' must be letters, digits, '_', '-' or '.'");
    paint("wood|ffffff", "paint 'wood' is not known, use solid, gradient or texture");
    paint("solid", "solid takes 1 field: <colour>");
    paint("solid|ffffff|000000", "solid takes 1 field: <colour>");
    for (const char* bad : {"fff", "0xffffff", "fffffg", "ffffffff0", ""})
        paint(std::string("solid|") + bad, std::string("colour '") + bad + "' is not rrggbb or rrggbbaa");
    paint("gradient|0,0|ffffff|0,1", "gradient takes 4 fields: <x,y>|<colour>|<x,y>|<colour>");
    paint("gradient|0,0|ffffff|0,1.01|000000", "'0,1.01' is not 2 shares of the box of the shape, each from 0 to 1");
    paint("gradient|-0.5,0|ffffff|0,1|000000", "'-0.5,0' is not 2 shares of the box of the shape, each from 0 to 1");
    paint("gradient|0,0,0|ffffff|0,1|000000", "'0,0,0' is not 2 shares of the box of the shape, each from 0 to 1");
    paint("gradient|0|ffffff|0,1|000000", "'0' is not 2 shares of the box of the shape, each from 0 to 1");
    paint("gradient|0,0|red|0,1|000000", "colour 'red' is not rrggbb or rrggbbaa");
    paint("gradient|0.5,1|ffffff|0.5,1|000000", "the gradient starts and ends at one point");
    paint("texture|wood|0,0,8,8|0,0,1,1",
          "texture takes 4 fields: <name>|<x,y,w,h in texels>|<x,y,w,h in shares of the box>|<colour>");
    paint("texture||0,0,8,8|0,0,1,1|ffffff", "texture name '' must be letters, digits, '_', '-' or '.'");
    paint("texture|wood|0,0,8,0.5|0,0,1,1|ffffff", "'0,0,8,0.5' is not a rectangle of at least one texel");
    paint("texture|wood|-1,0,8,8|0,0,1,1|ffffff", "'-1,0,8,8' is not a rectangle of at least one texel");
    paint("texture|wood|0,0,8|0,0,1,1|ffffff", "'0,0,8' is not a rectangle of at least one texel");
    paint("texture|wood|0,0,8,8|0,0,2,1|ffffff", "'0,0,2,1' is not 4 shares of the box of the shape, each from 0 to 1");
    paint("texture|wood|0,0,8,8|0,0,0,1|ffffff", "'0,0,0,1' covers nothing of the shape");
}

void options() {
    const std::string plain = "recipe|r|solid|ffffff\n";
    refused("material|glow\n", "1: material belongs to a recipe, declare one above it");
    refused("scale|1|1\nshape|a|evenodd\npath|M0 0H1V1Z\nedge|soft\n", "4: edge belongs to a recipe, declare one above it");
    refused(plain + "material|glow\nmaterial|glow\n", "3: material of recipe 'r' is already set");
    refused(plain + "edge|soft\nedge|hard\n", "3: edge of recipe 'r' is already set");
    refused(plain + "edge|sharp\n", "2: edge 'sharp' is not known, use soft or hard");
    refused(plain + "edge\n", "2: edge takes 1 field: soft or hard");
    refused(plain + "material|a|b\n", "2: material takes 1 field: <name>");
    refused(plain + "material|a b\n", "2: material name 'a b' must be letters, digits, '_', '-' or '.'");
    refused(plain + "# again\n" + plain, "3: recipe 'r' is already declared on line 1");
    refused("scale|1|1\nshape|a|evenodd\npath|M0 0H1V1Z\n" + plain + "path|M0 0H1V1Z\n",
            "5: path belongs to a shape or a ribbon, declare one above it");
    refused("scale|1|1\nshape|a|evenodd\n" + plain, "2: shape 'a' has no path");
    refused("scale|1|1\nshape|a|evenodd|r|x\n", "2: shape takes 2 or 3 fields: shape|<name>|<evenodd or nonzero>|<recipe>");
}

void sources() {
    std::string error;
    std::vector<uint8_t> out;
    const auto spoil = [&](const std::string& what, auto change) {
        RecipeSrc r;
        r.name = "r";
        r.rgba = r.rgba_end = 0xffffffff;
        r.paint = RecipePaint::Solid;
        check(bake_recipes({&r, 1}, out, error), "the sound recipe bakes: " + error);
        change(r);
        check(!bake_recipes({&r, 1}, out, error) && !error.empty() && out.empty(), what);
    };
    spoil("a recipe without a name bakes", [](RecipeSrc& r) { r.name.clear(); });
    spoil("a solid paint with a texture bakes", [](RecipeSrc& r) { r.texture = "wood"; });
    spoil("a texture paint without a texture bakes", [](RecipeSrc& r) { r.paint = RecipePaint::Texture; });
    spoil("a bad material name bakes", [](RecipeSrc& r) { r.material = "a b"; });
    spoil("a gradient of no length bakes", [](RecipeSrc& r) { r.paint = RecipePaint::Gradient; });
    check(!bake_recipes({}, out, error) && error == "there are no recipes to bake", "an empty table");
    RecipeSrc twin;
    twin.name = "r";
    twin.rgba = twin.rgba_end = 1;
    twin.paint = RecipePaint::Solid;
    const std::vector<RecipeSrc> twins{twin, twin};
    check(!bake_recipes(twins, out, error) && error == "recipe 'r' is declared twice", "twins: " + error);
}

} // namespace

int main() {
    paints();
    options();
    sources();
    std::printf("graphics-recipe-refusal: %s - %d cases\n", failures == 0 ? "PASS" : "FAIL", cases);
    return failures == 0 ? 0 : 1;
}
