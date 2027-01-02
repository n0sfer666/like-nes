#include <vector>

#include "load_checks.hpp"
#include "load_device.hpp"
#include "load_prices.hpp"
#include "load_shape_prices.hpp"

namespace renderload::checks {
namespace {

constexpr uint32_t W = 320, H = 180;

} // namespace

void prices_are_measured(const Device& device) {
    if (!device.timestamps) return;
    PassTimer timer;
    std::vector<Price> parts, shapes;
    check(timer.init(device.gpu.device, device.gpu.queue, PRICE_PASSES), "the price timer starts");
    const PriceRequest request{W, H, 2, 1, timer};
    check(measure_rounds(device.gpu, request, price_scene_parts, parts) && parts.size() == 5 &&
              measure_rounds(device.gpu, request, price_shapes, shapes) && shapes.size() == 6,
          "every price is measured");
}

} // namespace renderload::checks
