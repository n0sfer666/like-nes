#pragma once
#include <cstdint>
#include <span>
#include <vector>

#include "draw_runs.hpp"
#include "gpu.hpp"
#include "material_set.hpp"
#include "ribbon_golden.hpp"

namespace ribbon_effect_golden {

using ribbon_golden::Ribbon;

extern const char* const EFFECTS;

struct Size {
    uint32_t w = 0, h = 0;
};

struct Stage {
    explicit Stage(uint32_t room, uint32_t point_room)
        : items(room), keys(room), points(point_room), shapes(room), runs(room), draws(items, keys),
          list(points, shapes) {}

    std::vector<render::DrawItem> items;
    std::vector<uint64_t> keys;
    std::vector<render::RibbonPoint> points;
    std::vector<render::RibbonShape> shapes;
    std::vector<render::DrawRun> runs;
    render::DrawList draws;
    render::RibbonList list;
    render::QuadRenderer quads;
    render::FieldRenderer fields;
    render::MeshRenderer meshes;
    render::RibbonRenderer renderer;
    render::MaterialSet set;
    uint32_t built = 0;

    bool init(const GpuContext& gpu, render::RibbonBuild build,
              const render::PassFormat& format = WGPUTextureFormat_RGBA8Unorm);
    render::ShapeMaterial use(const char* name) const;
    bool push(const Ribbon& ribbon, int16_t layer, const render::ShapeMaterial& material);
    void clear();
    bool close(Size size);
    uint32_t draw(WGPURenderPassEncoder pass) const;
};

bool expect(bool ok, const char* what);
const char* name_of(render::RibbonBuild build);
std::vector<uint8_t> picture(GpuContext& gpu, const Stage& stage, Size size,
                             const render::PassFormat& format = WGPUTextureFormat_RGBA8Unorm);

int check_sheet(GpuContext& gpu, render::RibbonBuild build, bool srgb);
int check_builds(GpuContext& gpu);
int check_path(GpuContext& gpu, render::RibbonBuild build);
int check_box(GpuContext& gpu, render::RibbonBuild build);
int check_rolled(GpuContext& gpu, render::RibbonBuild build);
int check_once(GpuContext& gpu, render::RibbonBuild build);
int check_live(GpuContext& gpu, render::RibbonBuild build);
int check_refusals(GpuContext& gpu, render::RibbonBuild build);
int check_untold(GpuContext& gpu, render::RibbonBuild build);
int check_reload(GpuContext& gpu, render::RibbonBuild build);
int check_load(GpuContext& gpu, render::RibbonBuild build);
int check_limits(GpuContext& gpu);

} // namespace ribbon_effect_golden
