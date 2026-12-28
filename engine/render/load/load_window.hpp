#pragma once
#include <string>

#include "load_device.hpp"

namespace renderload {

int run_window(Device& device, const std::string& adapter, uint32_t w, uint32_t h);

} // namespace renderload
