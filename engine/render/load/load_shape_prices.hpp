#pragma once
#include <vector>

#include "load_prices.hpp"

namespace renderload {

bool price_shapes(const GpuContext& gpu, const PriceRequest& request, std::vector<Price>& out);

} // namespace renderload
