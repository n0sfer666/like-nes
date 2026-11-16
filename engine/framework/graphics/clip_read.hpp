#pragma once
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>

#include "clip_format.hpp"
#include "section_open.hpp"

namespace framework::graphics {

struct ClipView;
class ClipBoxRange;
ClipBoxRange frame_boxes(const ClipView& view, uint16_t frame);

struct ClipView {
    const ClipRow* row = nullptr;
    Clip clip;
    std::span<const ClipCel> cels;
    std::span<const uint32_t> events;
    const char* strings = nullptr;
private:
    friend class ClipTable;
    friend ClipBoxRange frame_boxes(const ClipView&, uint16_t);
    std::span<const ClipBox> boxes_;
};

class ClipTable {
public:
    bool open(const void* data, std::size_t size);
    bool valid() const { return view_.header != nullptr; }
    uint32_t count() const { return valid() ? view_.header->count : 0; }
    const char* name(uint32_t index) const;
    ClipView clip(uint32_t index) const;
    ClipView find(const char* name) const;
    const std::string& last_error() const { return last_error_; }

private:
    core::SectionView view_;
    const ClipRow* rows_ = nullptr;
    std::string last_error_;
};

struct ClipBoxView {
    std::string_view name;
    Rect16 rect{};
};

class ClipBoxRange {
public:
    class Iterator {
    public:
        ClipBoxView operator*() const;
        Iterator& operator++() { ++index_; return *this; }
        bool operator!=(const Iterator& other) const { return index_ != other.index_; }
    private:
        friend class ClipBoxRange;
        Iterator(std::span<const ClipBox> boxes, const char* strings, std::size_t index)
            : boxes_(boxes), strings_(strings), index_(index) {}
        std::span<const ClipBox> boxes_;
        const char* strings_ = nullptr;
        std::size_t index_ = 0;
    };

    Iterator begin() const { return Iterator(boxes_, strings_, 0); }
    Iterator end() const { return Iterator(boxes_, strings_, boxes_.size()); }
    ClipBoxView operator[](std::size_t index) const;
    std::size_t size() const { return boxes_.size(); }
    bool empty() const { return boxes_.empty(); }
private:
    friend ClipBoxRange frame_boxes(const ClipView&, uint16_t);
    ClipBoxRange(std::span<const ClipBox> boxes, const char* strings) : boxes_(boxes), strings_(strings) {}
    std::span<const ClipBox> boxes_;
    const char* strings_ = nullptr;
};

bool clip_rect_ok(const Rect16& r);
uint64_t clip_period_wide(std::span<const ClipFrame> frames, uint16_t flags);
const ClipCel* frame_cel(const ClipView& view, uint16_t frame);
ClipBoxRange frame_boxes(const ClipView& view, uint16_t frame);
bool find_box(const ClipView& view, uint16_t frame, std::string_view name, ClipBoxView& out);
const char* clip_event_name(const ClipView& view, AnimEvent event);

} // namespace framework::graphics
