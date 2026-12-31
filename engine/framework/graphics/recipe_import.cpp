#include "recipe_import.hpp"

#include <algorithm>
#include <span>

#include "text_fields.hpp"

namespace framework::graphics {
namespace {

bool refuse(std::string& why, const std::string& message) {
    why = message;
    return false;
}

bool named(const std::string& what, const std::string& name, std::string& why) {
    if (core::ascii_identifier(name)) return true;
    return refuse(why, what + " name '" + name + "' must be letters, digits, '_', '-' or '.'");
}

int hex(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

bool colour(const std::string& text, uint32_t& out, std::string& why) {
    const bool known = (text.size() == 6 || text.size() == 8) && std::ranges::all_of(text, [](char c) { return hex(c) >= 0; });
    if (!known) return refuse(why, "colour '" + text + "' is not rrggbb or rrggbbaa");
    out = 0;
    for (const char c : text) out = out << 4 | static_cast<uint32_t>(hex(c));
    if (text.size() == 6) out = out << 8 | 0xffu;
    return true;
}

bool numbers(const std::string& text, std::span<float> out) {
    std::size_t from = 0;
    for (std::size_t i = 0; i < out.size(); ++i) {
        const std::size_t comma = text.find(',', from);
        if ((comma == std::string::npos) != (i + 1 == out.size())) return false;
        fix32 value;
        if (!core::parse_fix(core::trim(text.substr(from, comma - from)), value)) return false;
        out[i] = static_cast<float>(value.raw) / 65536.0f;
        from = comma + 1;
    }
    return true;
}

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

bool read_recipe_option(const std::vector<std::string>& f, RecipeSrc& recipe, bool& taken, std::string& why) {
    if (f.size() != 2) return refuse(why, f[0] == "edge" ? "edge takes 1 field: soft or hard" : "material takes 1 field: <name>");
    if (taken) return refuse(why, f[0] + " of recipe '" + recipe.name + "' is already set");
    taken = true;
    if (f[0] == "material") {
        recipe.material = f[1];
        return named("material", f[1], why);
    }
    if (f[1] != "soft" && f[1] != "hard") return refuse(why, "edge '" + f[1] + "' is not known, use soft or hard");
    recipe.soft = f[1] == "soft";
    return true;
}

} // namespace framework::graphics
