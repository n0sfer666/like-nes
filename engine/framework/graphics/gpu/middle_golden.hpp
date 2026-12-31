#pragma once
#include <cstdint>
#include <memory>
#include <vector>

#include "material_set.hpp"
#include "mesh_golden_stage.hpp"
#include "pass_format.hpp"

namespace middle_golden {

inline constexpr uint32_t SIDE = 256;
inline constexpr uint32_t ITEMS = 160;
inline constexpr uint32_t QUADS = 16;
inline constexpr uint32_t FIELDS = 48;

struct Scene {
    mesh_golden::Stage stage{ITEMS, FIELDS};
    render::MaterialSet set;
};

using Frame = std::vector<uint8_t>;

bool expect(bool ok, const char* what);
std::unique_ptr<Scene> open(const GpuContext& gpu, const mesh_golden::Baked& baked, const render::PassFormat& target,
                            float least_middle = 0);
bool fill(Scene& scene, const mesh_golden::Baked& baked, uint32_t seed);
Frame shoot(GpuContext& gpu, const Scene& s, const render::PassFormat& target);
int check_reload(GpuContext& gpu, const mesh_golden::Baked& baked);
int check_refusals(GpuContext& gpu, const mesh_golden::Baked& baked);
int check_bodies(GpuContext& gpu, const mesh_golden::Baked& baked);
int check_pile(GpuContext& gpu, const mesh_golden::Baked& baked);

} // namespace middle_golden
