#include "lines.hpp"

#include <cstdio>
#include <string>

#include "ribbon_lines.hpp"
#include "scene.hpp"

bool Lines::load(render::QuadRenderer& quads) {
    // docs:begin(load)
    framework::graphics::RecipeTable table;
    if (!bundle.open("lines.bundle") || !effects.open("effects.bundle")) return false;
    if (!bundle.table("ribbons", ribbons) || !bundle.table("recipes", table)) return false;
    if (!quads.add_materials(effects.view, materials)) return false;
    const render::MaterialSet* const sets[] = {&materials};
    std::string error;
    if (!recipes.load(table, {.textures = {}, .materials = sets, .shapes = nullptr, .ribbons = &ribbons}, error)) {
        std::printf("%s\n", error.c_str());
        return false;
    }
    // docs:end(load)
    return true;
}

bool Lines::push(render::RibbonList& list, render::DrawList& draws, const char* name,
                 const render::ShapePlace& place) const {
    // docs:begin(push)
    const framework::graphics::RibbonView ribbon = ribbons.find(name);
    if (ribbon.row == nullptr) return false;
    const render::FieldBounds box = framework::graphics::ribbon_box(*ribbon.row);
    const framework::graphics::RibbonLook look = recipes.ribbon_look(ribbon.row->recipe, box);
    return framework::graphics::push_ribbon(list, draws, BACK, ribbon, place, look);
    // docs:end(push)
}

bool Lines::fill(render::RibbonList& list, render::DrawList& draws) const {
    // docs:begin(names)
    return push(list, draws, "rope", {.at = {352, 8}}) && push(list, draws, "plate", {.at = {352, 40}});
    // docs:end(names)
}
