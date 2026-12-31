#include "trim_read.hpp"

#include <algorithm>

#include "section_open.hpp"

namespace framework::graphics {

bool trim_row_ok(const TrimRow& row) {
    if (row.w == 0 || row.h == 0 || row.w > MAX_TRIM_SIDE || row.h > MAX_TRIM_SIDE) return false;
    const uint32_t right = row.w * TRIM_TEXEL, bottom = row.h * TRIM_TEXEL;
    return std::ranges::all_of(row.points, [&](const TrimPoint& p) { return p.x <= right && p.y <= bottom; });
}

uint64_t trim_double_area(const TrimRow& row) {
    uint64_t total = 0;
    for (uint32_t i = 0; i + 2 < TRIM_POINTS; ++i) {
        const TrimPoint &a = row.points[i], &b = row.points[i + 1], &c = row.points[i + 2];
        const int64_t cross = (int64_t{b.x} - a.x) * (int64_t{c.y} - a.y) - (int64_t{b.y} - a.y) * (int64_t{c.x} - a.x);
        total += static_cast<uint64_t>(cross < 0 ? -cross : cross);
    }
    return total;
}

bool TrimTable::open(const void* data, std::size_t size) {
    rows_ = {};
    core::SectionView v;
    if (!core::open_section(data, size, TRIM_MAGIC, TRIM_VERSION, sizeof(TrimRow), alignof(TrimRow), v)) return false;
    if (v.header->count == 0 || v.header->count > MAX_TRIMS) return false;
    const std::span<const TrimRow> rows = v.at<TrimRow>(v.header->rows_offset, v.header->count);
    if (!std::ranges::all_of(rows, trim_row_ok)) return false;
    rows_ = rows;
    return true;
}

uint16_t TrimTable::find(uint64_t texture_guid, uint32_t x, uint32_t y, uint32_t w, uint32_t h) const {
    for (std::size_t i = 0; i < rows_.size(); ++i) {
        const TrimRow& r = rows_[i];
        if (r.texture_guid == texture_guid && r.x == x && r.y == y && r.w == w && r.h == h)
            return static_cast<uint16_t>(i + 1);
    }
    return NO_TRIM;
}

} // namespace framework::graphics
