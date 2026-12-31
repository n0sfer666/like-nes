#include "trim_bake.hpp"

#include <algorithm>

#include "section_bake.hpp"
#include "trim_read.hpp"
#include "trim_strip.hpp"

namespace framework::graphics {
namespace {

bool inside(const TrimImage& image, const TrimCell& c) {
    return image.rgba.size() == uint64_t{image.w} * image.h * 4 && c.w != 0 && c.h != 0 && c.w <= MAX_TRIM_SIDE &&
           c.h <= MAX_TRIM_SIDE && c.x <= UINT16_MAX && c.y <= UINT16_MAX && c.x <= image.w && c.w <= image.w - c.x &&
           c.y <= image.h && c.h <= image.h - c.y;
}

void grow(TrimSpan& s, uint32_t at) {
    const int32_t v = static_cast<int32_t>(at);
    s = s.empty() ? TrimSpan{v, v + 1} : TrimSpan{std::min(s.lo, v), std::max(s.hi, v + 1)};
}

TrimSpan join(const TrimSpan& a, const TrimSpan& b) {
    if (a.empty() || b.empty()) return a.empty() ? b : a;
    return {std::min(a.lo, b.lo), std::max(a.hi, b.hi)};
}

TrimStrip strip_of(std::span<const TrimSpan> lines, uint32_t width) {
    constexpr int32_t TEXEL = TRIM_TEXEL;
    const int32_t right = static_cast<int32_t>(width) * TEXEL;
    std::vector<TrimSpan> fine(lines.size() * TRIM_TEXEL);
    for (std::size_t i = 0; i < fine.size(); ++i) {
        const std::size_t at = i / TRIM_TEXEL, part = i % TRIM_TEXEL;
        TrimSpan s = lines[at];
        if (part == 0 && at > 0) s = join(s, lines[at - 1]);
        if (part == TRIM_TEXEL - 1 && at + 1 < lines.size()) s = join(s, lines[at + 1]);
        if (!s.empty()) fine[i] = {std::max(s.lo * TEXEL - 1, 0), std::min(s.hi * TEXEL + 1, right)};
    }
    return trim_strip(fine, right);
}

void write(const TrimStrip& strip, bool columns, TrimRow& out) {
    for (uint32_t i = 0; i < TRIM_LEVELS; ++i) {
        const TrimLevel& l = strip[i];
        const auto at = static_cast<uint16_t>(l.at), lo = static_cast<uint16_t>(l.lo), hi = static_cast<uint16_t>(l.hi);
        out.points[2 * i] = columns ? TrimPoint{at, lo} : TrimPoint{lo, at};
        out.points[2 * i + 1] = columns ? TrimPoint{at, hi} : TrimPoint{hi, at};
    }
}

} // namespace

bool trim_cell(const TrimImage& image, const TrimCell& cell, TrimRow& out, TrimCount& count) {
    out = TrimRow{};
    count = TrimCount{};
    if (!inside(image, cell)) return false;
    std::vector<TrimSpan> rows(cell.h), columns(cell.w);
    count.cell = uint64_t{cell.w} * cell.h;
    for (uint32_t y = 0; y < cell.h; ++y)
        for (uint32_t x = 0; x < cell.w; ++x) {
            if (image.rgba[(uint64_t{cell.y + y} * image.w + cell.x + x) * 4 + 3] == 0) continue;
            ++count.seen;
            grow(rows[y], x);
            grow(columns[x], y);
        }
    out.x = static_cast<uint16_t>(cell.x);
    out.y = static_cast<uint16_t>(cell.y);
    out.w = static_cast<uint16_t>(cell.w);
    out.h = static_cast<uint16_t>(cell.h);
    TrimRow turned = out;
    write(strip_of(rows, cell.w), false, out);
    write(strip_of(columns, cell.h), true, turned);
    if (trim_double_area(turned) < trim_double_area(out)) out = turned;
    const uint64_t area = trim_double_area(out);
    constexpr uint64_t WHOLE = 2 * TRIM_TEXEL * TRIM_TEXEL;
    count.mesh = (area + WHOLE - 1) / WHOLE;
    return area < WHOLE * count.cell;
}

bool bake_trims(std::span<const TrimRow> rows, std::vector<uint8_t>& out, std::string& error) {
    out.clear();
    if (rows.empty() || rows.size() > MAX_TRIMS || !std::ranges::all_of(rows, trim_row_ok)) {
        error = "cannot bake " + std::to_string(rows.size()) + " trim meshes; allowed 1 to 65535, each inside its cell";
        return false;
    }
    core::SectionBuilder b(rows.size_bytes());
    return b.finish(TRIM_MAGIC, TRIM_VERSION, static_cast<uint32_t>(rows.size()), rows.data(), out, error);
}

} // namespace framework::graphics
