#include <cstdio>
#include <string>
#include <string_view>

#include "clip_debug.hpp"
#include "platform_args.hpp"
#include "platform_fs.hpp"
#include "player.hpp"
#include "probe_data.hpp"

namespace {

using namespace framework::graphics;
using Turn = CelPlace::Rotation;

int failures = 0;

void check(bool ok, const std::string& what) {
    if (ok) return;
    std::fprintf(stderr, "probe-clip: FAIL: %s\n", what.c_str());
    ++failures;
}

bool same(const ScreenRect& a, const ScreenRect& b) { return a.x == b.x && a.y == b.y && a.w == b.w && a.h == b.h; }

struct Placed {
    CelPlace at;
    ScreenRect cel, hand;
};

constexpr Placed PLACED[] = {
    {{100, 200, 1, false, Turn::None}, {92, 176, 16, 24}, {102, 186, 6, 4}},
    {{100, 200, 1, true, Turn::None}, {92, 176, 16, 24}, {92, 186, 6, 4}},
    {{100, 200, 1, false, Turn::Clockwise}, {100, 192, 24, 16}, {110, 202, 4, 6}},
    {{100, 200, 1, true, Turn::Clockwise}, {76, 192, 24, 16}, {86, 202, 4, 6}},
    {{100, 200, 1, false, Turn::Half}, {92, 200, 16, 24}, {92, 210, 6, 4}},
    {{100, 200, 1, true, Turn::Half}, {92, 200, 16, 24}, {102, 210, 6, 4}},
    {{100, 200, 1, false, Turn::CounterClockwise}, {76, 192, 24, 16}, {86, 192, 4, 6}},
    {{100, 200, 1, true, Turn::CounterClockwise}, {100, 192, 24, 16}, {110, 192, 4, 6}},
    {{100, 200, 2, true, Turn::Clockwise}, {52, 184, 48, 32}, {72, 204, 8, 12}},
};

void placement(const ClipView& swing) {
    const ClipCel* cel = frame_cel(swing, 1);
    ClipBoxView hand;
    if (cel == nullptr || !find_box(swing, 1, "hand", hand)) return check(false, "swing frame 1 has a cel and a hand");
    check(cel->x == 16 && cel->y == 24 && cel->w == 16 && cel->h == 24, "swing frame 1 is the second cell of row 1");
    for (std::size_t i = 0; i < std::size(PLACED); ++i) {
        check(same(cel_screen_rect(*cel, PLACED[i].at), PLACED[i].cel), "cel placement " + std::to_string(i));
        check(same(box_screen_rect(hand.rect, PLACED[i].at), PLACED[i].hand), "hand placement " + std::to_string(i));
    }
}

void areas(const ClipView& walk, const ClipView& swing) {
    ClipBoxView box;
    check(find_box(walk, 0, "body", box) && box.rect.y == -20 && box.rect.h == 20, "walk frame 0 body");
    check(find_box(walk, 1, "body", box) && box.rect.y == -18 && box.rect.h == 18, "walk frame 1 body");
    check(!find_box(swing, 0, "hand", box), "swing frame 0 has no hand");
    check(!find_box(swing, 2, "hand", box) && frame_boxes(swing, 2).size() == 1, "a 0x0 area is off");
}

void meshes(const TrimTable& trims, const ClipView& walk, const ClipView& swing) {
    for (const ClipView* clip : {&walk, &swing})
        for (const ClipCel& cel : clip->cels) {
            check(cel.trim != NO_TRIM && cel.trim <= trims.rows().size(), "a cel of a trimmed sheet has a mesh");
            if (cel.trim == NO_TRIM || cel.trim > trims.rows().size()) continue;
            const TrimRow& row = trims.rows()[cel.trim - 1];
            check(row.x == cel.x && row.y == cel.y && row.w == cel.w && row.h == cel.h, "the mesh is of the same cell");
            check(trim_double_area(row) < uint64_t{2} * TRIM_TEXEL * TRIM_TEXEL * row.w * row.h, "the mesh is smaller");
        }
}

void event_at(const ClipView& view, const char* name, uint32_t first, uint32_t second) {
    AnimPlayer player;
    AnimEvent event = ANIM_EVENT_NONE;
    check(anim_play(player, view.clip, &event, 1) == 0, std::string(name) + ": the first frame has no event");
    for (uint32_t tick = 1; tick <= 24; ++tick) {
        const bool fired = anim_step(player, &event, 1) == 1;
        check(fired == (tick == first || tick == second), std::string(name) + " at tick " + std::to_string(tick));
        if (fired) check(std::string_view(clip_event_name(view, event)) == name, std::string(name) + ": event name");
    }
}

} // namespace

int main(int argc, char** argv) {
    platform::Args args(argc, argv);
    probe::Data data;
    std::string error;
    if (!data.open(platform::exe_dir() + "/probe.bundle", error)) {
        std::fprintf(stderr, "probe-clip: FAIL: %s\n", error.c_str());
        return 1;
    }
    const ClipView walk = data.clips().find("probe/walk");
    const ClipView swing = data.clips().find("probe/swing");
    check(data.clips().count() == 2 && walk.cels.size() == 2 && swing.cels.size() == 3, "two clips, 2 and 3 frames");
    if (failures == 0) {
        placement(swing);
        areas(walk, swing);
        meshes(data.trims(), walk, swing);
        event_at(walk, "step", 6, 18);
        event_at(swing, "hit", 4, 4);
    }
    std::printf("probe-clip: %s\n", failures == 0 ? "PASS" : "FAIL");
    return failures == 0 ? 0 : 1;
}
