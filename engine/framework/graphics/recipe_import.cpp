#include "recipe_import.hpp"

#include <algorithm>
#include <span>

#include "recipe_fields.hpp"
#include "recipe_ribbon_import.hpp"

namespace framework::graphics {
namespace {

bool shares(const std::string& text, std::span<float> out, std::string& why) {
    const bool ok = numbers(text, out) && std::ranges::all_of(out, [](float v) { return v >= 0 && v <= 1; });
    if (ok) return true;
    return refuse(why, "'" + text + "' is not " + std::to_string(out.size()) +
                           " shares of the box of the shape, each from 0 to 1");
}

bool gradient(const std::vector<std::string>& f, RecipeSrc& out, std::string& why) {
    if (f.size() != 7) return refuse(why, "gradient takes 4 fields: <x,y>|<colour>|<x,y>|<colour>");
    const std::span<float> axis(out.axis);
    if (!shares(f[3], axis.first(2), why) || !colour(f[4], out.rgba, why) || !shares(f[5], axis.last(2), why) ||
        !colour(f[6], out.rgba_end, why))
        return false;
    if (axis[0] == axis[2] && axis[1] == axis[3]) return refuse(why, "the gradient starts and ends at one point");
    return true;
}

bool texture(const std::vector<std::string>& f, RecipeSrc& out, std::string& why) {
    if (f.size() != 7)
        return refuse(why, "texture takes 4 fields: <name>|<x,y,w,h in texels>|<x,y,w,h in shares of the box>|<colour>");
    if (!named("texture", f[3], why)) return false;
    out.texture = f[3];
    const bool cut = numbers(f[4], out.texels) && out.texels[0] >= 0 && out.texels[1] >= 0;
    if (!cut || out.texels[2] < 1 || out.texels[3] < 1)
        return refuse(why, "'" + f[4] + "' is not a rectangle of at least one texel");
    if (!shares(f[5], out.axis, why) || !colour(f[6], out.rgba, why)) return false;
    if (out.axis[2] == 0 || out.axis[3] == 0) return refuse(why, "'" + f[5] + "' covers nothing of the shape");
    out.rgba_end = out.rgba;
    return true;
}

} // namespace

bool read_recipe(const std::vector<std::string>& f, RecipeSrc& out, std::string& why) {
    if (f.size() < 3) return refuse(why, "recipe takes a name and a paint: recipe|<name>|<solid, gradient or texture>|...");
    if (!named("recipe", f[1], why)) return false;
    out.name = f[1];
    if (f[2] == "gradient") {
        out.paint = RecipePaint::Gradient;
        return gradient(f, out, why);
    }
    if (f[2] == "texture") {
        out.paint = RecipePaint::Texture;
        return texture(f, out, why);
    }
    if (f[2] != "solid") return refuse(why, "paint '" + f[2] + "' is not known, use solid, gradient or texture");
    if (f.size() != 4) return refuse(why, "solid takes 1 field: <colour>");
    if (!colour(f[3], out.rgba, why)) return false;
    out.rgba_end = out.rgba;
    return true;
}

bool read_recipe_option(const std::vector<std::string>& f, RecipeSrc& recipe, std::set<std::string>& taken,
                        std::string& why) {
    const std::string kind = f[0] == "pattern" && f.size() > 1 ? f[0] + " " + f[1] : f[0];
    if (!taken.insert(kind).second) return refuse(why, kind + " of recipe '" + recipe.name + "' is already set");
    if (kind == "pattern texture" && recipe.paint != RecipePaint::Texture)
        return refuse(why, "pattern texture of recipe '" + recipe.name + "' needs the paint texture");
    if (f[0] != "material" && f[0] != "edge") return read_ribbon_option(f, recipe.ribbon, why);
    if (f.size() != 2) return refuse(why, f[0] == "edge" ? "edge takes 1 field: soft or hard" : "material takes 1 field: <name>");
    if (f[0] == "material") {
        recipe.material = f[1];
        return named("material", f[1], why);
    }
    if (f[1] != "soft" && f[1] != "hard") return refuse(why, "edge '" + f[1] + "' is not known, use soft or hard");
    recipe.soft = f[1] == "soft";
    return true;
}

} // namespace framework::graphics
