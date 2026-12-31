#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "gpu.hpp"
#include "material_set.hpp"
#include "material_table.hpp"
#include "mesh_golden.hpp"
#include "mesh_golden_stage.hpp"

namespace shape_effect_golden {

struct Library {
    std::vector<uint8_t> bytes;
    mat::Table table;
};

extern const char* const EFFECTS;
inline constexpr uint32_t TILE_W = 3, TILE_H = 2;
inline constexpr uint8_t TILE[TILE_W * TILE_H * 4] = {255, 0, 0, 255, 0,   255, 0,   255, 0, 0,   255, 255,
                                                      255, 255, 0, 255, 0, 255, 255, 255, 255, 0, 255, 255};
inline constexpr uint32_t SEAM_W = 47;

bool expect(bool ok, const char* what);
bool bake_text(const char* text, Library& out);
bool bake_library(Library& out);
bool open(mesh_golden::Stage& stage, const GpuContext& gpu, const mesh_golden::Baked& baked, render::MaterialSet& set,
          const render::PassFormat& format = {}, float least_middle = 0);
render::ShapeMaterial use(const render::MaterialSet& set, const char* name);
std::vector<uint8_t> picture(GpuContext& gpu, const mesh_golden::Stage& stage, uint32_t w, uint32_t h,
                             WGPUTextureFormat format = WGPUTextureFormat_RGBA8Unorm);

int check_sheet(GpuContext& gpu, const mesh_golden::Baked& baked, const mesh_golden::Sheet& sheet, bool srgb);
int check_slide(GpuContext& gpu, const mesh_golden::Baked& baked);
int check_box(GpuContext& gpu, const mesh_golden::Baked& baked);
int check_aux(GpuContext& gpu, const mesh_golden::Baked& baked);
int check_colour(GpuContext& gpu, const mesh_golden::Baked& baked);
int check_edges(GpuContext& gpu, const mesh_golden::Baked& baked);
int check_unmarked(GpuContext& gpu, const mesh_golden::Baked& baked);
int check_fallback(GpuContext& gpu, const mesh_golden::Baked& baked);
int check_reload(GpuContext& gpu, const mesh_golden::Baked& baked);
int check_warm(GpuContext& gpu, const mesh_golden::Baked& baked);
int check_recipes(GpuContext& gpu, const mesh_golden::Baked& baked);

} // namespace shape_effect_golden
