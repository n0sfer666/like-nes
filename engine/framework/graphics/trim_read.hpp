#pragma once
#include <cstddef>
#include <cstdint>
#include <span>

#include "trim_format.hpp"

namespace framework::graphics {

class TrimTable {
public:
    bool open(const void* data, std::size_t size);
    std::span<const TrimRow> rows() const { return rows_; }
    uint16_t find(uint64_t texture_guid, uint32_t x, uint32_t y, uint32_t w, uint32_t h) const;
    uint16_t whole(uint64_t texture_guid, uint32_t w, uint32_t h) const { return find(texture_guid, 0, 0, w, h); }

private:
    std::span<const TrimRow> rows_;
};

bool trim_row_ok(const TrimRow& row);
uint64_t trim_double_area(const TrimRow& row);

} // namespace framework::graphics
