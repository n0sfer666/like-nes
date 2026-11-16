#include <cstdio>
#include <span>
#include <string>
#include <vector>

#include "clip_debug.hpp"
#include "clip_fixture.hpp"
#include "clip_import.hpp"
#include "clip_read.hpp"

namespace {

using namespace framework::graphics;
int failures = 0;

void check(bool ok, const char* what) {
    if (ok) return;
    std::printf("  FAIL: %s\n", what);
    ++failures;
}

std::span<const std::byte> bytes_of(const std::string& value) { return std::as_bytes(std::span(value)); }

bool png_size(const std::vector<uint8_t>& png, uint32_t& w, uint32_t& h) {
    if (png.size() < 24 || png[0] != 0x89 || png[1] != 'P' || png[2] != 'N' || png[3] != 'G' ||
        png[12] != 'I' || png[13] != 'H' || png[14] != 'D' || png[15] != 'R') return false;
    const auto be = [&](std::size_t at) {
        return (uint32_t{png[at]} << 24) | (uint32_t{png[at + 1]} << 16) | (uint32_t{png[at + 2]} << 8) | png[at + 3];
    };
    w = be(16);
    h = be(20);
    return true;
}

bool rect_is(const ClipBoxSrc& box, std::string_view name, int16_t x, int16_t y, int16_t w, int16_t h) {
    return box.name == name && box.rect.x == x && box.rect.y == y && box.rect.w == w && box.rect.h == h;
}

void test_sheet_names_and_off() {
    clip_fixture::FakeSource src = clip_fixture::source();
    std::vector<ClipSrc> out;
    std::string error;
    const std::string text = "image|brawler.png\ngrid|32|32\nclip|idle|row=0|from=0|to=0|ticks=6\n"
                             "box|idle|0|Area|-2|-4|2|2\nbox|idle|0|area|2|-4|2|2\n"
                             "box|idle|0|disabled|0|0|0|0\n";
    check(import_sheet("brawler", "areas.sheet", text, src, out, error), "named sheet areas import");
    check(out.size() == 1 && out[0].frames[0].boxes.size() == 2 &&
              out[0].frames[0].boxes[0].name == "Area" && out[0].frames[0].boxes[1].name == "area",
          "sheet keeps case-sensitive names and 0x0 disables the area");
}

void test_rotated_packed_frame() {
    framework::tiled::Image image{0x52, 0, 0};
    check(png_size(clip_fixture::ROTATED_PNG_HEADER, image.width, image.height), "rotated PNG header is 2 by 3");
    clip_fixture::FakeSource src;
    src.images = {{"rotated.png", image}};
    std::vector<ClipSrc> clips;
    std::string error;
    check(import_aseprite("packed", "rotated.json", bytes_of(clip_fixture::ROTATED_JSON), src, clips, error),
          "clockwise packed non-square Aseprite frame imports");
    if (clips.empty() || clips[0].frames.empty()) return;
    const ClipFrameSrc& frame = clips[0].frames[0];
    check(frame.rotated && frame.w == 3 && frame.h == 2 && frame.anchor_x == 1 && frame.anchor_y == 1,
          "physical packed extents transpose while cel and pivot stay upright");
    check(frame.boxes.size() == 1 && rect_is(frame.boxes[0], "blade", -1, -1, 2, 1),
          "slice geometry stays in logical cel orientation");
    std::vector<uint8_t> bytes;
    ClipTable table;
    check(bake_clips(clips, bytes, error) && table.open(bytes.data(), bytes.size()), "rotated frame bakes and opens");
    const ClipView view = table.find("packed/turn");
    if (view.row == nullptr || view.cels.empty()) return;
    const ScreenRect cel = cel_screen_rect(view.cels[0], {10, 20, 1, false, CelPlace::Rotation::Clockwise});
    ClipBoxView named;
    const bool found = find_box(view, 0, "blade", named);
    const ScreenRect area = box_screen_rect(named.rect, {10, 20, 1, false, CelPlace::Rotation::Clockwise});
    check((view.cels[0].flags & CLIP_CEL_ROTATED) != 0 && cel.x == 9 && cel.y == 19 && cel.w == 2 && cel.h == 3,
          "logical cel rotates clockwise around its pivot");
    check(found && area.x == 10 && area.y == 19 && area.w == 1 && area.h == 2,
          "named area rotates around the same pivot");
}

void test_quarter_turn_geometry() {
    const Rect16 rect{1, 2, 3, 4};
    const ScreenRect cw = box_screen_rect(rect, {10, 20, 1, false, CelPlace::Rotation::Clockwise});
    const ScreenRect half = box_screen_rect(rect, {10, 20, 1, false, CelPlace::Rotation::Half});
    const ScreenRect ccw = box_screen_rect(rect, {10, 20, 1, false, CelPlace::Rotation::CounterClockwise});
    const ScreenRect mirrored = box_screen_rect(rect, {10, 20, 1, true});
    check(cw.x == 4 && cw.y == 21 && cw.w == 4 && cw.h == 3, "clockwise turn rotates area about the pivot");
    check(half.x == 6 && half.y == 14 && half.w == 3 && half.h == 4, "half turn rotates area about the pivot");
    check(ccw.x == 12 && ccw.y == 16 && ccw.w == 4 && ccw.h == 3,
          "counterclockwise turn rotates area about the pivot");
    check(mirrored.x == 6 && mirrored.y == 22 && mirrored.w == 3 && mirrored.h == 4,
          "horizontal mirror keeps area attached to the pivot");
}

} // namespace

int main() {
    test_sheet_names_and_off();
    test_rotated_packed_frame();
    test_quarter_turn_geometry();
    std::printf("framework-graphics-clip-rotation: %s\n", failures == 0 ? "PASS" : "FAIL");
    return failures == 0 ? 0 : 1;
}
