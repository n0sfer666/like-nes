#pragma once
#include <cstdint>

#include "draw_list.hpp"
#include "live_ribbon.hpp"
#include "ribbon_list.hpp"

class Live {
public:
    bool fill(render::RibbonList& list, render::DrawList& draws, uint32_t frame);

private:
    bool add_wake(render::RibbonList& list, render::DrawList& draws, render::Point ship);
    bool add_cord(render::RibbonList& list, render::DrawList& draws, float sag);

    // docs:begin(room)
    render::LiveRibbon wake_{4};
    render::LiveRibbon cord_{9};
    // docs:end(room)
};
