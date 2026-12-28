#pragma once
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include "gpu.hpp"
#include "quad_types.hpp"

namespace renderload {

struct Overdraw {
    std::vector<uint8_t> counts;
    double mean = 0;
    uint32_t peak = 0;
    bool saturated = false;
};

Overdraw summarize_overdraw(std::vector<uint8_t> counts);
std::optional<Overdraw> count_overdraw(const GpuContext& gpu, std::span<const render::Quad> quads,
                                       uint32_t w, uint32_t h);
std::vector<uint8_t> overdraw_colors(std::span<const uint8_t> counts);

} // namespace renderload
