#include <algorithm>
#include <cstdio>
#include <vector>

#include "cel_quads.hpp"
#include "fixtrig.hpp"
#include "golden_target.hpp"
#include "gpu.hpp"
#include "layer_quads.hpp"
#include "platform_args.hpp"
#include "rotation_golden.hpp"

namespace {

using namespace framework::graphics;
using namespace rotation_golden;

constexpr uint32_t CAP = 16;
constexpr uint32_t CELL = 60;
constexpr int32_t TURNS[8] = {2000, 8192, 16384, 26000, 32768, 40000, 49152, 59000};
constexpr uint32_t LINE_COLORS[3] = {0xff4020ffu, 0x20ff40ffu, 0xf0f040ffu};

int fails = 0;

void check(bool ok, const char* what) {
    if (ok) return;
    std::printf("rotation-golden: FAIL: %s\n", what);
    ++fails;
}

fix32 at(uint32_t v) { return fix32::from_int(static_cast<int32_t>(v)); }

struct Scene {
    std::vector<Shape> shapes;
    std::vector<render::Quad> quads;
    std::vector<render::QuadRun> runs;
};

void add_sprites(Scene& s) {
    Sprite storage[CAP];
    uint64_t keys[CAP];
    Batch batches[1];
    SpriteList list(storage, keys, CAP);
    for (uint32_t i = 0; i < 8; ++i) {
        const framework::Rot r = framework::rotation(fix32::from_raw(TURNS[i]));
        Sprite sp;
        sp.center = {at(i % 4 * CELL + CELL / 2), at(i / 4 * CELL + CELL / 2)};
        if (i % 4 == 3) sp.center.x = sp.center.x + fix32::from_raw(fix32::ONE / 4);
        sp.half = {at(20), at(12)};
        sp.dir = {r.c, r.s};
        sp.flip = static_cast<uint8_t>(i);
        list.push(sp);
        s.shapes.push_back({sp.center, sp.half, sp.dir, sp.rgba, sp.flip, true});
    }
    const uint32_t batch_count = list.build(batches, 1);
    const TextureSize size{TEX_W, TEX_H};
    const QuadStats st =
        layer_quads(list, {batches, batch_count}, framework::tilemap::VisualMap{}, {&size, 1}, s.quads, s.runs);
    check(st.quads == 8 && st.runs == 1 && st.rejected == 0 && st.dropped == 0, "every rotated sprite is placed");
}

void add_lines(Scene& s) {
    DebugQuad overlay[3];
    DebugGlyphs glyphs;
    glyphs.has_solid = true;
    DebugDraw dd(overlay, 3, glyphs);
    dd.line({at(10), at(130)}, {at(70), at(170)}, at(6), LINE_COLORS[0]);
    dd.line({at(150), at(128)}, {at(90), at(172)}, at(5), LINE_COLORS[1]);
    dd.line({at(200), at(172)}, {at(212), at(126)}, at(7), LINE_COLORS[2]);
    check(dd.count() == 3 && dd.dropped() == 0, "every slanted line is taken");
    for (const DebugQuad& d : overlay) s.shapes.push_back({d.center, d.half, d.dir, d.rgba, 0, false});
    const DebugQuadStats st = debug_quads(overlay, std::span(s.quads).subspan(8, 3));
    check(st.quads == 3 && st.rejected == 0 && st.dropped == 0, "slanted overlay lines are placed");
    s.runs[1] = {8, 3, 1};
}

Scene build() {
    Scene s;
    s.quads.resize(11);
    s.runs.resize(2);
    add_sprites(s);
    add_lines(s);
    return s;
}

uint32_t differing(const std::vector<uint8_t>& px, const Reference& ref, const std::vector<uint8_t>& certain) {
    if (px.size() != ref.px.size()) return W * H;
    uint32_t n = 0;
    for (std::size_t i = 0; i < certain.size(); ++i)
        if (certain[i] != 0 && !std::equal(px.begin() + static_cast<std::ptrdiff_t>(i * 4),
                                           px.begin() + static_cast<std::ptrdiff_t>(i * 4 + 4),
                                           ref.px.begin() + static_cast<std::ptrdiff_t>(i * 4)))
            ++n;
    return n;
}

void target(GpuContext& gpu, const Scene& s, WGPUTextureFormat format, const char* name) {
    render::QuadRenderer qr;
    const std::vector<uint8_t> image = texels();
    const uint8_t solid[4] = {255, 255, 255, 255};
    if (!qr.init(gpu.device, gpu.queue, format, CAP) || !qr.add_texture(image.data(), TEX_W, TEX_H) ||
        !qr.add_texture(solid, 1, 1)) {
        check(false, "quad renderer");
        return;
    }
    check(qr.upload(s.quads, W, H), "quads uploaded");
    const std::vector<uint8_t> px = golden_target::render(gpu, qr, s.runs, W, H, CLEAR, format);
    const Reference right = reference(s.shapes, Rule::Right);
    const auto unsure = static_cast<uint32_t>(std::count(right.certain.begin(), right.certain.end(), uint8_t{0}));
    const uint32_t bad = differing(px, right, right.certain);
    std::printf("rotation-golden: %s: %u mismatched, %u on an edge left out\n", name, bad, unsure);
    check(bad == 0, "GPU frame equals the CPU reference");
    check(unsure < W * H / 50, "the reference decides nearly every pixel");
    const struct {
        Rule rule;
        const char* name;
    } broken[] = {{Rule::Opposite, "opposite sign"}, {Rule::Upright, "no rotation"},
                  {Rule::Corner, "corner pivot"}, {Rule::FlipBlind, "no flip"}};
    for (const auto& b : broken) {
        const uint32_t n = differing(px, reference(s.shapes, b.rule), right.certain);
        std::printf("rotation-golden: %s: control: %s %u\n", name, b.name, n);
        check(n > W * H / 50, "a broken reference diverges");
    }
}

} // namespace

int main(int argc, char** argv) {
    platform::Args utf8_argv(argc, argv);
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    const Scene s = build();
    GpuContext gpu;
    if (!gpu.init(nullptr)) {
        std::printf("rotation-golden: FAIL: no GPU adapter\n");
        return 1;
    }
    target(gpu, s, WGPUTextureFormat_RGBA8Unorm, "unorm");
    target(gpu, s, WGPUTextureFormat_RGBA8UnormSrgb, "srgb");
    gpu.shutdown();
    if (fails != 0) return 1;
    std::printf("rotation-golden: PASS\n");
    return 0;
}
