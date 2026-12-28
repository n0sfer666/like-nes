#pragma once
#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "gpu.hpp"
#include "load_times.hpp"

namespace renderload {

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
    double ns_per_tick = 0;
};

void add_round(std::vector<Price>& prices, const std::string& label,
               const std::array<LoadPoint, 3>& points);
bool measure_prices(const GpuContext& gpu, const PriceRequest& request, std::vector<Price>& out);

} // namespace renderload
