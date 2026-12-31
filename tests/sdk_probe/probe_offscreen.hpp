#pragma once
#include <cstdint>
#include <functional>
#include <vector>

#include "gpu.hpp"

namespace probe {

constexpr uint32_t SIDE = 64;

std::vector<uint8_t> offscreen(const GpuContext& gpu, const std::function<void(WGPURenderPassEncoder)>& draw);
bool is(const std::vector<uint8_t>& px, uint32_t x, uint32_t y, int r, int g, int b);

} // namespace probe
