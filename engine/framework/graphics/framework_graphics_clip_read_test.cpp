#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "clip_bake.hpp"
#include "clip_fixture.hpp"
#include "clip_read.hpp"
#include "text_fields.hpp"
#include "section_format.hpp"

namespace {

int fails = 0;

void check(bool ok, const char* what) {
    if (!ok) {
        std::printf("  FAIL: %s\n", what);
        ++fails;
    }
}

using namespace framework::graphics;

std::vector<uint8_t> bake(const std::vector<ClipSrc>& clips) {
    std::vector<uint8_t> out;
    std::string error;
    if (!bake_clips(clips, out, error)) std::printf("    bake: %s\n", error.c_str());
    return out;
}

std::vector<uint8_t> u32(uint32_t v) {
    std::vector<uint8_t> b(4);
    std::memcpy(b.data(), &v, 4);
    return b;
}

std::vector<uint8_t> u16(uint16_t v) {
    std::vector<uint8_t> b(2);
    std::memcpy(b.data(), &v, 2);
    return b;
}

void refused(const std::vector<uint8_t>& bytes, const char* what, const void* field, std::vector<uint8_t> patch) {
    std::vector<uint8_t> bad = bytes;
    const auto offset = static_cast<std::size_t>(static_cast<const uint8_t*>(field) - bytes.data());
    std::memcpy(bad.data() + offset, patch.data(), patch.size());
    ClipTable r;
    check(!r.open(bad.data(), bad.size()), what);
}

void test_corruptions() {
    const std::vector<uint8_t> bytes = bake(clip_fixture::clips());
    ClipTable t;
    const bool opened = t.open(bytes.data(), bytes.size());
    const ClipView run = t.find("hero/run");
    const ClipView jab = t.find("hero/jab");
    check(opened && run.row != nullptr && jab.row != nullptr && run.row->box_count == 4, "fixture table opens");
    if (run.row == nullptr || jab.row == nullptr || run.row->box_count != 4) return;
    const auto* run_boxes = reinterpret_cast<const ClipBox*>(bytes.data() + run.row->box_offset);
    framework::core::SectionHeader head{};
    std::memcpy(&head, bytes.data(), sizeof(head));
    refused(bytes, "wrong magic", bytes.data(), {'L', 'N', 'C', 'X'});
    refused(bytes, "unknown flags", &run.row->flags, u16(4));
    refused(bytes, "zero frames", &run.row->frame_count, u16(0));
    refused(bytes, "name past the strings", &run.row->name_offset, u32(0xFFFF));
    refused(bytes, "frames inside the rows", &run.row->frame_offset, u32(head.rows_offset));
    refused(bytes, "cels at the strings", &run.row->cel_offset, u32(head.strings_offset));
    refused(bytes, "misaligned boxes", &run.row->box_offset, u32(run.row->box_offset + 1));
    refused(bytes, "more events than frames", &run.row->event_count, u32(4));
    refused(bytes, "event block past the strings", &jab.row->event_count, u32(2));
    refused(bytes, "row shares frames of the row before", &jab.row->frame_offset, u32(run.row->frame_offset));
    refused(bytes, "region past the frames", &run.clip.frames[0].region, u16(3));
    refused(bytes, "frame of zero ticks", &run.clip.frames[1].duration, u16(0));
    refused(bytes, "event past the table", &run.clip.frames[1].event, u16(2));
    refused(bytes, "cel of zero width", &run.cels[1].w, u16(0));
    refused(bytes, "unknown cel flags", &run.cels[1].flags, u16(2));
    refused(bytes, "cel boxes past the block", &run.cels[2].box_count, u16(2));
    refused(bytes, "area name past the strings", &run_boxes[0].name_offset, u32(0xFFFF));
    refused(bytes, "duplicate area names", &run_boxes[1].name_offset, u32(run_boxes[0].name_offset));
    refused(bytes, "areas out of order", &run_boxes[0].name_offset, u32(run_boxes[2].name_offset));
    refused(bytes, "box of zero height", &run_boxes[3].rect.h, u16(0));
    refused(bytes, "box past 32767", &run_boxes[3].rect.x, u16(32760));
    refused(bytes, "event name past the strings", &run.events[0], u32(0xFFFF));
    std::vector<uint8_t> cut(bytes.begin(), bytes.end() - 8);
    ClipTable r;
    check(!r.open(cut.data(), cut.size()), "truncated section");
    check(r.last_error().find("malformed") != std::string::npos, "malformed data has a distinct diagnostic");
    std::vector<uint8_t> v1 = bytes;
    const uint32_t old_version = 1;
    std::memcpy(v1.data() + offsetof(framework::core::SectionHeader, version), &old_version, sizeof(old_version));
    check(!r.open(v1.data(), v1.size()) && r.last_error().find("rebuild the bundle from sources") != std::string::npos,
          "version 1 is refused with source rebuild guidance");
}

void test_long_period() {
    std::vector<ClipSrc> clips = clip_fixture::clips();
    clips[1].frames.assign(65535, ClipFrameSrc{0, 0, 1, 1, 0, 0, 65535, "", {}});
    clips[1].flags = CLIP_LOOP;
    const std::vector<uint8_t> bytes = bake(clips);
    ClipTable t;
    check(t.open(bytes.data(), bytes.size()), "65535 frames of 65535 ticks fit 32 bits once through");
    const ClipView jab = t.find("hero/jab");
    if (jab.row == nullptr) return;
    refused(bytes, "ping-pong doubles the period past 32 bits", &jab.row->flags, u16(CLIP_LOOP | CLIP_PINGPONG));
}

uint32_t boxes_at(const ClipView& v, uint64_t tick) {
    return static_cast<uint32_t>(frame_boxes(v, clip_frame_at(v.clip, tick)).size());
}

void test_frame_boxes() {
    const std::vector<uint8_t> bytes = bake(clip_fixture::clips());
    ClipTable t;
    t.open(bytes.data(), bytes.size());
    const ClipView run = t.find("hero/run");
    const ClipView jab = t.find("hero/jab");
    if (run.row == nullptr || jab.row == nullptr) {
        check(false, "fixture clips found");
        return;
    }
    const ClipBoxRange first = frame_boxes(run, 0);
    check(first.size() == 3 && first[0].name == "hurt-body" && first[1].name == "hurt-head" &&
              first[1].rect.y == -24 && first[2].name == "push",
          "first frame: named areas sorted by exact name");
    check(boxes_at(run, 2) == 3 && boxes_at(run, 3) == 0,
          "last tick of frame 0 keeps the hurt boxes, first tick of frame 1 has none");
    check(boxes_at(run, 6) == 0 && boxes_at(run, 7) == 1,
          "the hit box comes on the first tick of the last frame");
    check(frame_boxes(run, 2).size() == 1 && frame_boxes(run, 2)[0].name == "attack" &&
              frame_boxes(run, 2)[0].rect.x == 2 && boxes_at(run, 9) == 1 && boxes_at(run, 10) == 3,
          "the loop wraps from one area's frame to the first frame's three named areas");
    ClipBoxView found;
    check(find_box(jab, 1, "attack-wide", found) && found.rect.x == 4 &&
              !find_box(jab, 1, "ATTACK-WIDE", found),
          "area lookup preserves case");
    check(frame_cel(run, 3) == nullptr && frame_boxes(run, 3).empty(), "frame past the clip");
    check(frame_cel(ClipView{}, 0) == nullptr && frame_boxes(ClipView{}, 0).empty(),
          "frame of no clip");
    check(frame_cel(run, 2) == &run.cels[run.clip.frames[2].region], "frame_cel follows the region");
}

} // namespace

int main() {
    test_corruptions();
    test_long_period();
    test_frame_boxes();
    std::printf("framework-graphics-clip-read: %s\n", fails == 0 ? "PASS" : "FAIL");
    return fails == 0 ? 0 : 1;
}
