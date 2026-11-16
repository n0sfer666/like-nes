#include <cstdio>
#include <cstring>
#include <functional>
#include <string>
#include <vector>

#include "clip_bake.hpp"
#include "clip_fixture.hpp"
#include "clip_read.hpp"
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

bool same(const Rect16& a, int16_t x, int16_t y, int16_t w, int16_t h) {
    return a.x == x && a.y == y && a.w == w && a.h == h;
}

void test_round_trip(const std::vector<uint8_t>& bytes) {
    ClipTable t;
    check(t.open(bytes.data(), bytes.size()), "baked table opens");
    check(t.count() == 2, "two clips");
    check(std::strcmp(t.name(0), "hero/run") == 0 && std::strcmp(t.name(1), "hero/jab") == 0, "names in order");
    const ClipView run = t.find("hero/run");
    check(run.row != nullptr && run.row->texture_guid == 0xA1, "texture guid on the row");
    if (run.row == nullptr) return;
    check(run.clip.frame_count == 3 && run.clip.flags == CLIP_LOOP, "run: frames and flags");
    check(run.clip.frames[0].region == 0 && run.clip.frames[2].region == 2, "region is the frame index");
    check(run.clip.frames[1].duration == 4, "duration in ticks");
    check(run.events.size() == 1 && run.clip.frames[0].event == 1 && run.clip.frames[1].event == ANIM_EVENT_NONE &&
              run.clip.frames[2].event == 1,
          "one event name shared by two frames");
    check(std::strcmp(clip_event_name(run, 1), "step") == 0, "event name");
    check(std::strcmp(clip_event_name(run, 2), "") == 0 && std::strcmp(clip_event_name(run, 0), "") == 0,
          "no name past the table or for none");
    const ClipCel& c0 = run.cels[0];
    check(c0.x == 0 && c0.w == 16 && c0.h == 24 && c0.anchor_x == 8 && c0.anchor_y == 24, "cel rect and anchor");
    const ClipBoxRange b0 = frame_boxes(run, 0);
    check(b0.size() == 3, "three boxes on frame 0");
    if (b0.size() == 3)
        check(b0[0].name == "hurt-body" && b0[1].name == "hurt-head" && b0[2].name == "push" &&
                  same(b0[0].rect, -6, -16, 12, 16),
              "boxes sorted by name");
    check(frame_boxes(run, 1).empty(), "frame without boxes");
    const ClipBoxRange b2 = frame_boxes(run, 2);
    check(b2.size() == 1 && same(b2[0].rect, 2, -18, 10, 6), "named box keeps its rect");
    const ClipView jab = t.find("hero/jab");
    check(jab.row != nullptr && jab.clip.flags == CLIP_PINGPONG && jab.row->box_count == 1, "jab: own box block");
    if (jab.row != nullptr) {
        const ClipBoxView wide = frame_boxes(jab, 1)[0];
        check(jab.cels[1].anchor_x == -3 && jab.cels[1].anchor_y == 30 &&
                  wide.name == "attack-wide",
              "anchor may leave the cel");
    }
    check(t.find("hero/idle").row == nullptr && t.find(nullptr).row == nullptr, "unknown name finds nothing");
}

struct Bad {
    const char* what;
    std::function<void(std::vector<ClipSrc>&)> edit;
    const char* message;
};

void test_bake_refusals() {
    const Bad cases[] = {
        {"no clip", [](auto& c) { c.clear(); }, "no clip to bake"},
        {"unnamed clip", [](auto& c) { c[1].name.clear(); }, "needs a name"},
        {"duplicate clip", [](auto& c) { c[1].name = "hero/run"; }, "declared twice"},
        {"clip without frames", [](auto& c) { c[1].frames.clear(); }, "allowed 1 to 65535"},
        {"unknown flags", [](auto& c) { c[0].flags = 4; }, "unknown flags"},
        {"zero side", [](auto& c) { c[0].frames[1].h = 0; }, "zero side"},
        {"zero duration", [](auto& c) { c[0].frames[1].duration = 0; }, "zero ticks"},
        {"invalid area name", [](auto& c) { c[0].frames[0].boxes[0].name = "bad/name"; }, "invalid area name"},
        {"reserved pivot", [](auto& c) { c[0].frames[0].boxes[0].name = "pivot"; }, "invalid area name"},
        {"negative box side", [](auto& c) { c[0].frames[2].boxes[0].rect.w = -1; }, "zero or negative side"},
        {"same box twice", [](auto& c) { c[0].frames[0].boxes[1].name = c[0].frames[0].boxes[0].name; },
         "same area name twice"},
        {"box past 32767", [](auto& c) { c[0].frames[2].boxes[0].rect.x = 32760; }, "ends past 32767"},
        {"period past 32 bits",
         [](auto& c) {
             c[1].flags = CLIP_LOOP | CLIP_PINGPONG;
             c[1].frames.assign(65535, ClipFrameSrc{0, 0, 1, 1, 0, 0, 65535, "", {}});
         },
         "lasts more than 4294967295 ticks"},
    };
    for (const Bad& c : cases) {
        std::vector<ClipSrc> src = clip_fixture::clips();
        c.edit(src);
        std::vector<uint8_t> out;
        std::string error;
        const bool ok = bake_clips(src, out, error);
        check(!ok && error.find(c.message) != std::string::npos, c.what);
        if (ok || error.find(c.message) == std::string::npos) std::printf("    got: %s\n", error.c_str());
    }
}

void test_case_sensitive_names() {
    std::vector<ClipSrc> src = clip_fixture::clips();
    src[0].frames[1].boxes = {{"Area", {1, 1, 2, 2}}, {"area", {3, 3, 2, 2}}};
    std::vector<uint8_t> bytes;
    std::string error;
    ClipTable table;
    check(bake_clips(src, bytes, error) && table.open(bytes.data(), bytes.size()), "case variants bake and open");
    const ClipView view = table.find("hero/run");
    const ClipBoxRange areas = frame_boxes(view, 1);
    ClipBoxView upper, lower;
    check(areas.size() == 2 && areas[0].name == "Area" && areas[1].name == "area" &&
              find_box(view, 1, "Area", upper) && find_box(view, 1, "area", lower) &&
              upper.rect.x == 1 && lower.rect.x == 3,
          "names sort and compare with case preserved");
}

} // namespace

int main() {
    std::vector<uint8_t> bytes;
    std::string error;
    check(bake_clips(clip_fixture::clips(), bytes, error), "clips bake");
    if (!error.empty()) std::printf("    %s\n", error.c_str());
    if (bytes.size() >= sizeof(framework::core::SectionHeader)) {
        framework::core::SectionHeader header{};
        std::memcpy(&header, bytes.data(), sizeof(header));
        check(header.version == 2, "writer emits clip section v2");
    }
    test_round_trip(bytes);
    std::vector<uint8_t> repeated;
    check(bake_clips(clip_fixture::clips(), repeated, error) && repeated == bytes,
          "named areas bake deterministically in name order");
    test_bake_refusals();
    test_case_sensitive_names();
    std::printf("framework-graphics-clip-bake: %s\n", fails == 0 ? "PASS" : "FAIL");
    return fails == 0 ? 0 : 1;
}
