#include "draw_list.hpp"

#include <algorithm>

namespace render {
namespace {

constexpr int32_t LAYER_BIAS = 32768;

uint64_t draw_key(int16_t layer, uint32_t submitted) {
    return static_cast<uint64_t>(int32_t{layer} + LAYER_BIAS) << 32 | submitted;
}

bool same_texture(uint32_t a, uint32_t b) { return a == b || a == ANY_TEXTURE || b == ANY_TEXTURE; }

DrawBreak between(const DrawRun& run, const DrawItem& item, const QuadRun& next) {
    if (run.kind != item.kind) return DrawBreak::Kind;
    if (run.range.material != next.material) return DrawBreak::Material;
    if (!same_texture(run.range.texture, next.texture)) return DrawBreak::Texture;
    const bool params = next.material == NO_MATERIAL || run.range.params + run.range.count == next.params;
    return run.range.first + run.range.count == next.first && params ? DrawBreak::First : DrawBreak::Range;
}

bool reordered(DrawKind kind) {
    return kind == DrawKind::Fields || kind == DrawKind::Meshes || kind == DrawKind::Ribbons;
}

} // namespace

const char* draw_break_name(DrawBreak cause) {
    switch (cause) {
        case DrawBreak::First: return "first";
        case DrawBreak::Kind: return "kind";
        case DrawBreak::Texture: return "texture";
        case DrawBreak::Material: return "material";
        case DrawBreak::Range: return "range";
    }
    return "unknown";
}

DrawList::DrawList(std::span<DrawItem> items, std::span<uint64_t> keys)
    : items_(items.first(std::min(items.size(), keys.size()))), keys_(keys) {}

void DrawList::clear() {
    count_ = dropped_ = undrawn_ = 0;
    std::fill(std::begin(breaks_), std::end(breaks_), 0u);
    built_ = false;
}

bool DrawList::push(DrawKind kind, int16_t layer, const QuadRun& range) {
    if (range.count == 0) return true;
    if (count_ == items_.size()) {
        ++dropped_;
        return false;
    }
    items_[count_] = {range, kind, layer};
    keys_[count_] = draw_key(layer, count_);
    ++count_;
    built_ = false;
    return true;
}

const DrawItem& DrawList::drawn(uint32_t i) const { return items_[static_cast<uint32_t>(keys_[i])]; }

uint32_t DrawList::build(std::span<DrawRun> out) {
    std::sort(keys_.begin(), keys_.begin() + count_);
    std::fill(std::begin(breaks_), std::end(breaks_), 0u);
    undrawn_ = 0;
    built_ = true;
    uint32_t runs = 0;
    uint32_t ordered[DRAW_KINDS] = {};
    for (uint32_t i = 0; i < count_; ++i) {
        const DrawItem& item = drawn(i);
        QuadRun next = item.range;
        if (reordered(item.kind)) {
            uint32_t& placed = ordered[static_cast<uint32_t>(item.kind)];
            next.first = next.params = placed;
            placed += next.count;
        }
        const DrawBreak cause = runs == 0 ? DrawBreak::First : between(out[runs - 1], item, next);
        if (runs != 0 && cause == DrawBreak::First) {
            QuadRun& range = out[runs - 1].range;
            range.count += next.count;
            if (range.texture == ANY_TEXTURE) range.texture = next.texture;
            continue;
        }
        if (runs == out.size()) {
            undrawn_ = count_ - i;
            break;
        }
        if (runs != 0) ++breaks_[static_cast<uint32_t>(cause)];
        out[runs++] = {next, item.kind, cause, item.layer};
    }
    return runs;
}

} // namespace render
