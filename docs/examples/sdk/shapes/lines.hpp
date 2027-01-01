#pragma once
#include "draw_list.hpp"
#include "material_set.hpp"
#include "ribbon_list.hpp"
#include "screen.hpp"

struct Lines {
    Bundle bundle, effects;
    framework::graphics::RibbonTable ribbons;
    framework::graphics::RecipeBook recipes;
    render::MaterialSet materials;

    bool load(render::QuadRenderer& quads);
    bool push(render::RibbonList& list, render::DrawList& draws, const char* name, const render::ShapePlace& place) const;
    bool fill(render::RibbonList& list, render::DrawList& draws) const;
};
