#pragma once
#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "gpu.hpp"
#include "load_blur.hpp"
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

struct PriceRequest {
    uint32_t width = 0;
    uint32_t height = 0;
    uint32_t frames = 0;
    uint32_t rounds = 0;
    render::PassTimer& timer;
};

void add_round(std::vector<Price>& prices, const std::string& label,
               const std::array<LoadPoint, 3>& points);
bool measure_prices(const GpuContext& gpu, const PriceRequest& request, std::vector<Price>& out);

} // namespace renderload
