#pragma once
#include <cstdint>
#include <span>
#include <string>
#include <vector>

#include "trim_format.hpp"

namespace framework::graphics {

struct TrimImage {
    std::span<const uint8_t> rgba;
    uint32_t w = 0;
    uint32_t h = 0;
};

struct TrimCell {
    uint32_t x = 0;
    uint32_t y = 0;
    uint32_t w = 0;
    uint32_t h = 0;
};

struct TrimCount {
    uint64_t cell = 0;
    uint64_t seen = 0;
    uint64_t mesh = 0;
};

bool trim_cell(const TrimImage& image, const TrimCell& cell, TrimRow& out, TrimCount& count);
bool bake_trims(std::span<const TrimRow> rows, std::vector<uint8_t>& out, std::string& error);

} // namespace framework::graphics
