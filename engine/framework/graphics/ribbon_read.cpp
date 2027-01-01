#include "ribbon_read.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <set>

#include "recipe_format.hpp"
#include "section_names.hpp"

namespace framework::graphics {
namespace {

bool row_ok(const RibbonRow& r) {
    for (const float v : {r.min_x, r.min_y, r.max_x, r.max_y, r.min_scale, r.max_scale})
        if (!std::isfinite(v)) return false;
    if (!(r.min_x < r.max_x) || !(r.min_y < r.max_y)) return false;
    return r.min_scale > 0 && r.min_scale <= r.max_scale && r.recipe != NO_RECIPE && r.line_count != 0 &&
           r.point_count <= MAX_RIBBON_POINTS;
}

bool line_ok(const RibbonLine& line, std::span<const RibbonDot> points) {
    if (line.closed > 1 || points.size() < 2 + line.closed) return false;
    return std::ranges::any_of(points, [&](const RibbonDot& p) { return p.x != points[0].x || p.y != points[0].y; });
}

} // namespace

bool ribbon_lines_ok(const RibbonRow& r, std::span<const RibbonLine> lines, std::span<const RibbonDot> points) {
    if (!row_ok(r) || lines.size() != r.line_count || points.size() != r.point_count) return false;
    for (const RibbonDot& p : points)
        if (!(p.x >= r.min_x && p.x <= r.max_x && p.y >= r.min_y && p.y <= r.max_y)) return false;
    for (const RibbonLine& line : lines) {
        if (line.point_count > points.size() || !line_ok(line, points.first(line.point_count))) return false;
        points = points.subspan(line.point_count);
    }
    return points.empty();
}

bool RibbonTable::open(const void* data, std::size_t size) {
    *this = RibbonTable{};
    core::SectionView v;
    if (!core::open_section(data, size, RIBBON_MAGIC, RIBBON_VERSION, sizeof(RibbonRow), alignof(RibbonRow), v))
        return false;
    if (v.header->count == 0) return false;
    const std::span<const RibbonRow> rows = v.at<RibbonRow>(v.header->rows_offset, v.header->count);
    core::SectionNameRanks ranks;
    if (!core::section_name_ranks(v, ranks)) return false;
    std::set<std::size_t> taken;
    uint64_t line_offset = rows[0].line_offset;
    uint64_t point_offset = rows[0].point_offset;
    for (const RibbonRow& r : rows) {
        std::span<const RibbonLine> lines;
        std::span<const RibbonDot> points;
        const auto name = ranks.find(r.name_offset);
        if (name == ranks.end() || !taken.insert(name->second).second) return false;
        if (r.line_offset != line_offset || r.point_offset != point_offset) return false;
        if (!v.take(r.line_offset, r.line_count, lines) || !v.take(r.point_offset, r.point_count, points)) return false;
        if (!ribbon_lines_ok(r, lines, points)) return false;
        line_offset += lines.size_bytes();
        point_offset += points.size_bytes();
    }
    view_ = v;
    rows_ = rows;
    return true;
}

const char* RibbonTable::name(uint32_t index) const {
    return index < count() ? view_.strings + rows_[index].name_offset : "";
}

RibbonView RibbonTable::ribbon(uint32_t index) const {
    if (index >= count()) return {};
    const RibbonRow& r = rows_[index];
    return {&r, view_.at<RibbonLine>(r.line_offset, r.line_count), view_.at<RibbonDot>(r.point_offset, r.point_count)};
}

uint32_t RibbonTable::index_of(const char* wanted) const {
    if (wanted == nullptr) return NO_RIBBON;
    for (uint32_t i = 0; i < count(); ++i)
        if (std::strcmp(name(i), wanted) == 0) return i;
    return NO_RIBBON;
}

RibbonView RibbonTable::find(const char* wanted) const { return ribbon(index_of(wanted)); }

} // namespace framework::graphics
