#include "clip_read.hpp"

#include <cstring>
#include <limits>

#include "section_names.hpp"

namespace framework::graphics {
namespace {

bool cel_ok(const ClipCel& c, std::span<const ClipBox> boxes, const core::SectionNameRanks& ranks,
            uint32_t& next_box) {
    if (c.w == 0 || c.h == 0 || (c.flags & ~CLIP_CEL_FLAGS_ALL) != 0 ||
        c.first_box != next_box || uint32_t{c.first_box} + c.box_count > boxes.size()) return false;
    const std::span<const ClipBox> own = boxes.subspan(c.first_box, c.box_count);
    std::size_t previous_rank = 0;
    for (std::size_t i = 0; i < own.size(); ++i) {
        if (!clip_rect_ok(own[i].rect)) return false;
        const auto found = ranks.find(own[i].name_offset);
        if (found == ranks.end()) return false;
        const std::size_t rank = found->second;
        if (i != 0 && rank <= previous_rank) return false;
        previous_rank = rank;
    }
    next_box += c.box_count;
    return true;
}

bool after(uint32_t offset, std::size_t bytes, uint64_t& cursor) {
    if (offset < cursor) return false;
    cursor = uint64_t{offset} + bytes;
    return true;
}

bool row_ok(const core::SectionView& v, const ClipRow& r, uint64_t& cursor,
            const core::SectionNameRanks& ranks) {
    std::span<const ClipFrame> frames;
    std::span<const ClipCel> cels;
    std::span<const ClipBox> boxes;
    std::span<const uint32_t> events;
    if (!v.text(r.name_offset) || (r.flags & ~CLIP_FLAGS_ALL) != 0 || r.frame_count == 0 ||
        r.event_count > r.frame_count)
        return false;
    if (!v.take(r.frame_offset, r.frame_count, frames) || !v.take(r.cel_offset, r.frame_count, cels) ||
        !v.take(r.box_offset, r.box_count, boxes) || !v.take(r.event_offset, r.event_count, events))
        return false;
    if (!after(r.frame_offset, frames.size_bytes(), cursor) || !after(r.cel_offset, cels.size_bytes(), cursor) ||
        !after(r.box_offset, boxes.size_bytes(), cursor) || !after(r.event_offset, events.size_bytes(), cursor))
        return false;
    for (const uint32_t e : events)
        if (!v.text(e)) return false;
    for (const ClipFrame& f : frames)
        if (f.region >= r.frame_count || f.duration == 0 || f.event > r.event_count) return false;
    if (clip_period_wide(frames, r.flags) > std::numeric_limits<uint32_t>::max()) return false;
    uint32_t next_box = 0;
    for (const ClipCel& c : cels)
        if (!cel_ok(c, boxes, ranks, next_box)) return false;
    if (next_box != boxes.size()) return false;
    return true;
}

} // namespace

bool ClipTable::open(const void* data, std::size_t size) {
    view_ = core::SectionView{};
    rows_ = nullptr;
    last_error_.clear();
    uint32_t version = 0;
    if (!core::section_version(data, size, CLIP_MAGIC, version)) {
        last_error_ = "malformed clip section";
        return false;
    }
    if (version != CLIP_VERSION) {
        last_error_ = "unsupported clip section version " + std::to_string(version);
        if (version < CLIP_VERSION) last_error_ += "; rebuild the bundle from sources";
        return false;
    }
    core::SectionView v;
    if (!core::open_section(data, size, CLIP_MAGIC, CLIP_VERSION, sizeof(ClipRow), alignof(ClipRow), v)) {
        last_error_ = "malformed clip section";
        return false;
    }
    const std::span<const ClipRow> rows = v.at<ClipRow>(v.header->rows_offset, v.header->count);
    core::SectionNameRanks ranks;
    if (!core::section_name_ranks(v, ranks, "pivot")) {
        last_error_ = "malformed clip section string pool";
        return false;
    }
    uint64_t cursor = v.rows_end;
    for (const ClipRow& r : rows)
        if (!row_ok(v, r, cursor, ranks)) {
            last_error_ = "malformed clip section contents";
            return false;
        }
    view_ = v;
    rows_ = rows.data();
    return true;
}

const char* ClipTable::name(uint32_t index) const {
    if (index >= count()) return "";
    return view_.strings + rows_[index].name_offset;
}

ClipView ClipTable::clip(uint32_t index) const {
    if (index >= count()) return {};
    const ClipRow& r = rows_[index];
    ClipView c;
    c.row = &r;
    c.clip = Clip{view_.at<ClipFrame>(r.frame_offset, r.frame_count).data(), r.frame_count, r.flags};
    c.cels = view_.at<ClipCel>(r.cel_offset, r.frame_count);
    c.boxes_ = view_.at<ClipBox>(r.box_offset, r.box_count);
    c.events = view_.at<uint32_t>(r.event_offset, r.event_count);
    c.strings = view_.strings;
    return c;
}

ClipView ClipTable::find(const char* wanted) const {
    if (wanted == nullptr) return {};
    for (uint32_t i = 0; i < count(); ++i)
        if (std::strcmp(name(i), wanted) == 0) return clip(i);
    return {};
}

bool clip_rect_ok(const Rect16& r) {
    constexpr int32_t far = std::numeric_limits<int16_t>::max();
    return r.w > 0 && r.h > 0 && int32_t{r.x} + r.w <= far && int32_t{r.y} + r.h <= far;
}

uint64_t clip_period_wide(std::span<const ClipFrame> frames, uint16_t flags) {
    uint64_t total = 0;
    for (const ClipFrame& f : frames) total += f.duration;
    if ((flags & CLIP_PINGPONG) == 0 || frames.size() < 2) return total;
    return 2 * total - frames.front().duration - frames.back().duration;
}

const ClipCel* frame_cel(const ClipView& view, uint16_t frame) {
    if (frame >= view.clip.frame_count || view.clip.frames == nullptr) return nullptr;
    const RegionId region = view.clip.frames[frame].region;
    return region < view.cels.size() ? &view.cels[region] : nullptr;
}

ClipBoxView ClipBoxRange::Iterator::operator*() const {
    const ClipBox& box = boxes_[index_];
    const char* name = strings_ == nullptr ? "" : strings_ + box.name_offset;
    return {name, box.rect};
}

ClipBoxView ClipBoxRange::operator[](std::size_t index) const {
    if (index >= boxes_.size()) return {};
    const ClipBox& box = boxes_[index];
    const char* name = strings_ == nullptr ? "" : strings_ + box.name_offset;
    return {name, box.rect};
}

ClipBoxRange frame_boxes(const ClipView& view, uint16_t frame) {
    const ClipCel* cel = frame_cel(view, frame);
    if (cel == nullptr) return ClipBoxRange({}, nullptr);
    if (std::size_t{cel->first_box} + cel->box_count > view.boxes_.size()) return ClipBoxRange({}, nullptr);
    return ClipBoxRange(view.boxes_.subspan(cel->first_box, cel->box_count), view.strings);
}

bool find_box(const ClipView& view, uint16_t frame, std::string_view name, ClipBoxView& out) {
    for (const ClipBoxView box : frame_boxes(view, frame)) {
        if (box.name == name) {
            out = box;
            return true;
        }
    }
    out = {};
    return false;
}

const char* clip_event_name(const ClipView& view, AnimEvent event) {
    if (event == ANIM_EVENT_NONE || event > view.events.size() || view.strings == nullptr) return "";
    return view.strings + view.events[event - 1u];
}

} // namespace framework::graphics
