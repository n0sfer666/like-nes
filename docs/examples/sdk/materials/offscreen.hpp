#pragma once
#include <cstdint>
#include <span>
#include <vector>

#include "gpu.hpp"
#include "quad_batch.hpp"

std::vector<uint8_t> draw_offscreen(const GpuContext& gpu, const render::QuadRenderer& renderer,
                                    std::span<const render::QuadRun> runs, uint32_t width, uint32_t height);
