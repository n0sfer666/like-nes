#include "ribbon_lines.hpp"

namespace framework::graphics {

namespace {

bool whole(const RibbonView& ribbon) {
    uint64_t points = 0;
    for (const RibbonLine& line : ribbon.lines) points += line.point_count;
    return !ribbon.lines.empty() && points == ribbon.points.size();
}

} // namespace

bool push_ribbon(render::RibbonList& list, render::DrawList& draws, int16_t layer, const RibbonView& ribbon,
                 const render::ShapePlace& place, const RibbonLook& look) {
    if (!whole(ribbon)) {
        list.refuse();
        return false;
    }
    render::RibbonStyle style = look.style;
    std::span<const RibbonDot> rest = ribbon.points;
    bool taken = true;
    for (const RibbonLine& line : ribbon.lines) {
        style.closed = line.closed != 0;
        taken = list.push(draws, layer, rest.first(line.point_count), place, style, look.material) && taken;
        rest = rest.subspan(line.point_count);
    }
    return taken;
}

} // namespace framework::graphics
