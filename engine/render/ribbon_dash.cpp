#include "ribbon_dash.hpp"

#include <algorithm>
#include <cmath>

namespace render {

bool dash_valid(const RibbonDash& dash) {
    return dash.length >= 0 && dash.gap >= 0 && std::isfinite(dash.length + dash.gap) && std::isfinite(dash.shift);
}

bool dash_invisible(const RibbonStyle& style) {
    return style.dash.gap > 0 && style.dash.length == 0 && style.cap == RibbonCap::Butt;
}

void fill_ribbon_dash(RibbonShape& shape, const RibbonStyle& style, double start) {
    if (style.dash.gap == 0) return;
    const float told = style.dash.length + style.dash.gap;
    const float fit = style.closed ? shape.length / std::max(std::round(shape.length / told), 1.0f) / told : 1;
    const float length = style.dash.length * fit, period = told * fit;
    const bool butt = style.cap == RibbonCap::Butt;
    if (period * shape.scale <= 1) {
        shape.fade *= butt ? style.dash.length / told : 1;
        return;
    }
    const float shift = static_cast<float>(std::fmod(start + double{style.dash.shift}, double{told})) * fit;
    shape.dash[0] = length;
    shape.dash[1] = period;
    shape.dash[2] = shift < 0 ? shift + period : shift;
    shape.dash[3] = butt && style.soft ? std::min(length * shape.scale, 1.0f) : 1;
}

} // namespace render
