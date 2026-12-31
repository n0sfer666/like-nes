#include "field_shape.hpp"

#include <algorithm>
#include <cmath>

#include "shape_check.hpp"

namespace render {
namespace {

bool positive(float v) { return v > 0; }

float at_least(float& v, float least) {
    if (v >= least) return 1;
    const float share = v / least;
    v = least;
    return share;
}

float thin_line(float& width, float reach, float least) {
    const float across = std::min((reach + width) / least, 1.0f);
    const float share = at_least(width, least);
    return share < 1 ? share * across : 1;
}

FieldBounds around(float x, float y, float half_x, float half_y) {
    return {x - half_x, y - half_y, x + half_x, y + half_y};
}

void include(FieldBounds& b, float x, float y) {
    b.min_x = std::min(b.min_x, x);
    b.min_y = std::min(b.min_y, y);
    b.max_x = std::max(b.max_x, x);
    b.max_y = std::max(b.max_y, y);
}

void grow(FieldBounds& b, float by) {
    b.min_x -= by;
    b.min_y -= by;
    b.max_x += by;
    b.max_y += by;
}

FieldBounds arc_bounds(const FieldCell& c, float radius, float sine, float cosine) {
    const float ax = c.dx * cosine, ay = c.dy * cosine;
    const float sx = -c.dy * sine, sy = c.dx * sine;
    FieldBounds b = around(c.x + (ax + sx) * radius, c.y + (ay + sy) * radius, 0, 0);
    include(b, c.x + (ax - sx) * radius, c.y + (ay - sy) * radius);
    if (c.dx >= cosine) include(b, c.x + radius, c.y);
    if (-c.dx >= cosine) include(b, c.x - radius, c.y);
    if (c.dy >= cosine) include(b, c.x, c.y + radius);
    if (-c.dy >= cosine) include(b, c.x, c.y - radius);
    return b;
}

FieldBounds cell_bounds(const FieldCell& c) {
    const float* s = c.size;
    const float ux = std::abs(c.dx), uy = std::abs(c.dy);
    switch (static_cast<FieldKind>(c.kind)) {
        case FieldKind::Ellipse:
            return around(c.x, c.y, std::hypot(s[0] * ux, s[1] * uy), std::hypot(s[0] * uy, s[1] * ux));
        case FieldKind::Ring: return around(c.x, c.y, s[0] + s[1], s[0] + s[1]);
        case FieldKind::Arc: {
            FieldBounds b = arc_bounds(c, s[0], s[2], s[3]);
            grow(b, s[1]);
            return b;
        }
        case FieldKind::Sector: {
            FieldBounds b = arc_bounds(c, s[0], s[1], s[2]);
            include(b, c.x, c.y);
            return b;
        }
        case FieldKind::Capsule: return around(c.x, c.y, ux * s[0] + s[1], uy * s[0] + s[1]);
        case FieldKind::Rect:
        case FieldKind::RoundRect:
            return around(c.x, c.y, ux * s[0] + uy * s[1], uy * s[0] + ux * s[1]);
        case FieldKind::Circle:
        case FieldKind::Polygon: break;
    }
    return around(c.x, c.y, s[0], s[0]);
}

float merge_reach(std::size_t count, float merge) {
    float reach = 0;
    for (std::size_t i = 1; i < count && merge > 0; ++i) {
        const float left = 1 - reach / merge;
        reach += merge / 4 * left * left;
    }
    return reach;
}

FieldCell exact_cell(const Field& f) {
    return {f.at.x, f.at.y, f.dir.x, f.dir.y, {f.size[0], f.size[1], f.size[2], f.size[3]}, static_cast<uint32_t>(f.kind), 1};
}

} // namespace

bool field_valid(const Field& f) {
    const float* s = f.size;
    for (const float v : {f.at.x, f.at.y, s[0], s[1], s[2], s[3]})
        if (!std::isfinite(v)) return false;
    if (!unit_dir(f.dir)) return false;
    switch (f.kind) {
        case FieldKind::Circle: return positive(s[0]);
        case FieldKind::Ellipse:
        case FieldKind::Rect: return positive(s[0]) && positive(s[1]);
        case FieldKind::Ring: return positive(s[1]) && s[0] >= s[1];
        case FieldKind::Arc: return positive(s[0]) && positive(s[1]) && s[2] >= 0 && unit_dir({s[2], s[3]});
        case FieldKind::Sector: return positive(s[0]) && s[1] >= 0 && unit_dir({s[1], s[2]});
        case FieldKind::Capsule: return s[0] >= 0 && positive(s[1]);
        case FieldKind::RoundRect:
            return positive(s[0]) && positive(s[1]) && s[2] >= 0 && s[2] <= std::min(s[0], s[1]);
        case FieldKind::Polygon: return positive(s[0]) && positive(s[1]) && unit_dir({s[2], s[3]});
    }
    return false;
}

FieldCell field_cell(const Field& f, float pixel) {
    FieldCell c = exact_cell(f);
    const float least = pixel / 2;
    switch (f.kind) {
        case FieldKind::Circle:
        case FieldKind::Sector:
        case FieldKind::Polygon: {
            const float share = at_least(c.size[0], least);
            c.fade = share * share;
            break;
        }
        case FieldKind::Ellipse:
        case FieldKind::Rect:
        case FieldKind::RoundRect:
            c.fade = at_least(c.size[0], least) * at_least(c.size[1], least);
            break;
        case FieldKind::Ring: c.fade = thin_line(c.size[1], 2 * c.size[0], least); break;
        case FieldKind::Arc:
            c.fade = thin_line(c.size[1], c.size[0] * std::min(std::atan2(c.size[2], c.size[3]), 2.0f), least);
            break;
        case FieldKind::Capsule: c.fade = thin_line(c.size[1], c.size[0], least); break;
    }
    return c;
}

FieldBounds cells_bounds(std::span<const FieldCell> cells, float merge) {
    FieldBounds all = cell_bounds(cells.front());
    for (const FieldCell& c : cells.subspan(1)) {
        const FieldBounds b = cell_bounds(c);
        include(all, b.min_x, b.min_y);
        include(all, b.max_x, b.max_y);
    }
    grow(all, merge_reach(cells.size(), merge));
    return all;
}

FieldBounds field_bounds(std::span<const Field> fields, float merge) {
    FieldCell cells[MAX_SHAPE_FIELDS];
    if (fields.empty() || fields.size() > MAX_SHAPE_FIELDS) return {};
    std::ranges::transform(fields, cells, exact_cell);
    return cells_bounds(std::span(cells).first(fields.size()), merge);
}

} // namespace render
