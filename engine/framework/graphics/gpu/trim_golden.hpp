#pragma once
#include <cstdint>
#include <span>
#include <vector>

#include "gpu.hpp"
#include "quad_batch.hpp"
#include "trim_read.hpp"

namespace trim_golden {

inline constexpr uint32_t SLOT = 128;
inline constexpr uint32_t W = SLOT * 8;
inline constexpr uint32_t CELLS = 5;
inline constexpr uint32_t H = SLOT * CELLS;
inline constexpr uint32_t SHEET_W = 80;
inline constexpr uint32_t SHEET_H = 64;
inline constexpr uint64_t SHEET = 77;
inline constexpr uint8_t CLEAR[4] = {40, 90, 160, 255};

struct Pose {
    float scale = 1;
    float shift = 0;
    float degrees = 0;
};
inline constexpr Pose TRIPLED{3};
inline constexpr Pose UPRIGHT[] = {{1},       {1, 0.5f},    {2, 0.5f},    {2, 0.25f},  TRIPLED,
                                   {3, 0.5f}, {0.5f},       {1.5f},       {0.25f},     {2.5f},
                                   {2.7f},    {2.7f, 0.35f}, {1, 0, 90}, {1, 0.5f, 90}, {3, 0.5f, 180}};
inline constexpr Pose TIES[] = {{1, 0.5f}, {2, 0.5f}, {3, 0.5f}, {0.5f},
                                {1, 0.5f, 90}, {3, 0.5f, 90}, {1, 0.5f, 180}};
inline constexpr uint32_t TURNS = 30;
inline constexpr Pose TURNED[] = {{1, 0.13f}, {2, 0.37f}};

struct Assets {
    std::vector<uint8_t> sheet;
    std::vector<uint8_t> solid;
    std::vector<uint8_t> section;
    framework::graphics::TrimTable trims;
};

bool expect(bool ok, const char* what);
bool bake(Assets& out);
std::vector<render::Quad> quads(const Assets& assets, const Pose& pose);
std::vector<uint8_t> spoiled(const Assets& assets);
std::vector<uint8_t> shared(const Assets& assets);
bool draw_paths(const Assets& assets);

struct Stage {
    render::QuadRenderer quads;
    uint32_t material = render::NO_MATERIAL;
    bool init(const GpuContext& gpu, const Assets& assets, WGPUTextureFormat format);
};
std::vector<uint8_t> shoot(GpuContext& gpu, Stage& stage, std::span<const render::Quad> quads,
                           std::span<const render::QuadRun> runs, WGPUTextureFormat format);
uint32_t painted(const std::vector<uint8_t>& px);
uint32_t apart(const std::vector<uint8_t>& a, const std::vector<uint8_t>& b);
bool stretched(GpuContext& gpu, const Assets& assets, Stage& whole, Stage& cut, WGPUTextureFormat format);
bool even_ties(GpuContext& gpu, const Assets& assets, Stage& whole, WGPUTextureFormat format);

} // namespace trim_golden
