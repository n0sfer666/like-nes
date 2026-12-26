#pragma once
#include <cstdint>
#include <span>

namespace asset {

bool has_transparency(std::span<const uint8_t> rgba);
void premultiply_rgba8(std::span<uint8_t> rgba);

} // namespace asset
