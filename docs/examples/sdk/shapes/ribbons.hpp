#pragma once
#include "draw_list.hpp"
#include "gpu.hpp"
#include "quad_batch.hpp"
#include "ribbon_batch.hpp"

// docs:begin(room)
inline constexpr uint32_t MAX_RIBBONS = 8;
inline constexpr uint32_t MAX_RIBBON_POINTS = 256;

struct Ribbons {
    render::RibbonPoint points[MAX_RIBBON_POINTS];
    render::RibbonShape shapes[MAX_RIBBONS];
    render::RibbonList list{points, shapes};
    render::RibbonRenderer renderer;

    bool start(const GpuContext& gpu, const render::PassFormat& format);
    bool fill(render::DrawList& draws);
    bool upload(const render::DrawList& draws, const render::QuadRenderer& quads);
};
// docs:end(room)
