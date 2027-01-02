#pragma once
#include <cstddef>
#include <cstdint>
#include <span>

#include "ribbon_format.hpp"
#include "section_open.hpp"

namespace framework::graphics {

inline constexpr uint32_t NO_RIBBON = 0xffffffffu;

struct RibbonView {
    const RibbonRow* row = nullptr;
    std::span<const RibbonLine> lines;
    std::span<const RibbonDot> points;
};

class RibbonTable {
public:
    bool open(const void* data, std::size_t size);
    bool valid() const { return view_.header != nullptr; }
    uint32_t count() const { return static_cast<uint32_t>(rows_.size()); }
    const char* name(uint32_t index) const;
    RibbonView ribbon(uint32_t index) const;
    uint32_t index_of(const char* name) const;
    RibbonView find(const char* name) const;

private:
    core::SectionView view_;
    std::span<const RibbonRow> rows_;
};

bool ribbon_lines_ok(const RibbonRow& row, std::span<const RibbonLine> lines, std::span<const RibbonDot> points);

} // namespace framework::graphics
