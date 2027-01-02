#pragma once
#include <array>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include "gpu.hpp"
#include "load_blur.hpp"
#include "load_gpu.hpp"
#include "load_measure.hpp"
#include "load_times.hpp"
#include "pass_timer.hpp"

namespace renderload {

inline constexpr uint32_t BLURS_MAX = 12;
inline constexpr uint32_t PRICE_PASSES = BLURS_MAX * Blur::PASSES;

struct Price {
    std::string label;
    Samples rounds;
    uint32_t flat_rounds = 0;
    double fit_error = 0;
};

using Counts = std::array<uint32_t, 3>;
using DrawCount = std::function<void(WGPUCommandEncoder, PassTimer&, uint32_t)>;

struct Workload {
    const char* label;
    Counts counts;
    double units_per_count;
    DrawCount draw;
};

struct PriceRequest {
    uint32_t width = 0;
    uint32_t height = 0;
    uint32_t frames = 0;
    uint32_t rounds = 0;
    PassTimer& timer;
};

using PriceRound = bool (*)(const GpuContext&, const PriceRequest&, std::vector<Price>&);

void add_round(std::vector<Price>& prices, const std::string& label,
               const std::array<LoadPoint, 3>& points);
bool price(const GpuContext& gpu, const PriceRequest& request, const Workload& work,
           std::vector<Price>& out);
bool price_scene_parts(const GpuContext& gpu, const PriceRequest& request, std::vector<Price>& out);
bool measure_rounds(const GpuContext& gpu, const PriceRequest& request, PriceRound round,
                    std::vector<Price>& out);

} // namespace renderload
