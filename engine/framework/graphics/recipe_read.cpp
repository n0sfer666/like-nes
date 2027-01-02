#include "recipe_read.hpp"

#include <algorithm>
#include <cstring>
#include <set>

#include "section_names.hpp"

namespace framework::graphics {
namespace {

constexpr float RECIPE_LIMIT = 32768;

bool zero(std::span<const float> values) {
    return std::ranges::all_of(values, [](float v) { return v == 0; });
}

bool shares(std::span<const float> values) {
    return std::ranges::all_of(values, [](float v) { return v >= 0 && v <= 1; });
}

bool texels_ok(std::span<const float, 4> t) {
    if (!std::ranges::all_of(t, [](float v) { return v >= 0 && v <= RECIPE_LIMIT; })) return false;
    return t[2] >= 1 && t[3] >= 1;
}

bool within(float v, float low, float high) { return v >= low && v <= high; }

bool stop_empty(const RecipeStop& s) { return s.at == 0 && s.width == 0 && s.rgba == 0; }

bool dash_ok(const RecipeRibbon& r) {
    if (r.dash.gap == 0) return r.dash.length == 0 && r.dash.shift == 0;
    return within(r.dash.length, 0, RECIPE_LIMIT) && within(r.dash.gap, 0, RECIPE_LIMIT) &&
           within(r.dash.shift, -RECIPE_LIMIT, RECIPE_LIMIT) &&
           (r.dash.length > 0 || r.cap != static_cast<uint32_t>(RecipeCap::Butt));
}

bool texture_ok(const RecipeTexture& t) {
    return t.along_path == 0 ? t.repeat == 0 : t.along_path == 1 && within(t.repeat, 0, RECIPE_LIMIT);
}

} // namespace

bool recipe_paint_ok(const RecipeRow& r) {
    if (r.soft > 1) return false;
    if (r.ribbon.texture.along_path != 0 && static_cast<RecipePaint>(r.paint) != RecipePaint::Texture) return false;
    switch (static_cast<RecipePaint>(r.paint)) {
        case RecipePaint::Solid: return r.rgba_end == r.rgba && zero(r.axis) && zero(r.texels);
        case RecipePaint::Gradient:
            return shares(r.axis) && zero(r.texels) && (r.axis[0] != r.axis[2] || r.axis[1] != r.axis[3]);
        case RecipePaint::Texture:
            return r.rgba_end == r.rgba && shares(r.axis) && r.axis[2] > 0 && r.axis[3] > 0 && texels_ok(r.texels);
    }
    return false;
}

bool recipe_ribbon_ok(const RecipeRibbon& r) {
    if (!texture_ok(r.texture) || r.once > 1) return false;
    const std::span<const RecipeStop> stops(r.stops);
    if (r.stop_count > stops.size() || !std::ranges::all_of(stops.subspan(r.stop_count), stop_empty)) return false;
    if (r.width == 0) return r.join == 0 && r.miter == 0 && r.cap == 0 && r.along == 0 && r.stop_count == 0 &&
                             r.dash.gap == 0 && r.texture.along_path == 0 && r.once == 0 && dash_ok(r);
    if (!within(r.width, 0, RECIPE_LIMIT) || !within(r.miter, 1, RECIPE_LIMIT)) return false;
    if (r.join > static_cast<uint32_t>(RecipeJoin::Round) || r.cap > static_cast<uint32_t>(RecipeCap::Round) ||
        r.along > static_cast<uint32_t>(RecipeAlong::Whole) || !dash_ok(r))
        return false;
    float last = 0;
    bool visible = r.stop_count == 0;
    for (const RecipeStop& s : stops.first(r.stop_count)) {
        if (!within(s.at, last, 1) || !within(s.width, 0, RECIPE_LIMIT)) return false;
        last = s.at;
        visible = visible || s.width > 0;
    }
    return visible;
}

bool RecipeTable::open(const void* data, std::size_t size) {
    *this = RecipeTable{};
    core::SectionView v;
    if (!core::open_section(data, size, RECIPE_MAGIC, RECIPE_VERSION, sizeof(RecipeRow), alignof(RecipeRow), v))
        return false;
    if (v.header->count == 0) return false;
    const std::span<const RecipeRow> rows = v.at<RecipeRow>(v.header->rows_offset, v.header->count);
    core::SectionNameRanks ranks;
    if (!core::section_name_ranks(v, ranks)) return false;
    std::set<std::size_t> taken;
    for (const RecipeRow& r : rows) {
        const auto name = ranks.find(r.name_offset);
        if (name == ranks.end() || !taken.insert(name->second).second || !recipe_paint_ok(r) ||
            !recipe_ribbon_ok(r.ribbon))
            return false;
        if (r.material_offset != 0 && !ranks.contains(r.material_offset)) return false;
        const bool textured = static_cast<RecipePaint>(r.paint) == RecipePaint::Texture;
        if (textured ? !ranks.contains(r.texture_offset) : r.texture_offset != 0) return false;
    }
    view_ = v;
    rows_ = rows;
    return true;
}

const char* RecipeTable::text(uint32_t index, uint32_t RecipeRow::*offset) const {
    return index < count() ? view_.strings + rows_[index].*offset : "";
}

const char* RecipeTable::name(uint32_t index) const { return text(index, &RecipeRow::name_offset); }

const char* RecipeTable::texture(uint32_t index) const { return text(index, &RecipeRow::texture_offset); }

const char* RecipeTable::material(uint32_t index) const { return text(index, &RecipeRow::material_offset); }

uint32_t RecipeTable::index_of(const char* wanted) const {
    if (wanted == nullptr) return NO_RECIPE;
    for (uint32_t i = 0; i < count(); ++i)
        if (std::strcmp(name(i), wanted) == 0) return i;
    return NO_RECIPE;
}

} // namespace framework::graphics
