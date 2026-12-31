#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <ranges>

#include "field_make.hpp"
#include "shape_effect_golden.hpp"

namespace shape_effect_golden {
namespace {

using mesh_golden::Stage;

constexpr uint32_t SIDE = 96;
constexpr render::ShapePlace MESH_AT{{24, 24}}, FIELD_AT{{72, 24}};

bool near(const std::vector<uint8_t>& px, uint32_t x, uint32_t y, const uint8_t* want, int slack = 1) {
    const std::size_t at = (std::size_t{y} * SIDE + x) * 4;
    if (px.size() < at + 4) return false;
    return std::ranges::all_of(std::views::iota(0, 3), [&](int c) { return std::abs(int{px[at + static_cast<std::size_t>(c)]} - int{want[c]}) <= slack; });
}

bool both(Stage& s, uint32_t mesh, const render::ShapePaint& fill, const render::ShapeMaterial& m) {
    s.clear();
    return s.meshes.push(s.draws, 0, mesh, MESH_AT, fill, true, m) &&
           s.fields.push(s.draws, 0, render::field_rect({}, 16, 10), FIELD_AT, {.fill = fill}, m) && s.close(SIDE, SIDE);
}

bool slid(GpuContext& gpu, Stage& s, uint32_t mesh, const render::ShapeMaterial& m, float shift,
          const render::ShapePaint& fill, const render::ShapePaint& moved) {
    if (!expect(both(s, mesh, fill, m), "a box and a field slide")) return false;
    const std::vector<uint8_t> px = picture(gpu, s, SIDE, SIDE);
    if (!expect(both(s, mesh, moved, {}), "a box and a field with the paint moved by hand")) return false;
    const std::vector<uint8_t> want = picture(gpu, s, SIDE, SIDE);
    uint32_t wrong = 0, holes = 0;
    for (const uint32_t left : {8u, 56u})
        for (uint32_t y = 16; y < 32; ++y)
            for (uint32_t x = left + 1; x < left + 31; ++x) {
                const float at = static_cast<float>(x - left) + 0.5f + shift;
                const bool past = at < 0 || at > 32;
                const uint8_t* expected = past ? field_golden::CLEAR : &want[(std::size_t{y} * SIDE + x) * 4];
                wrong += near(px, x, y, expected, 2) ? 0u : 1u;
                holes += past ? 1u : 0u;
            }
    std::printf("shape-effect-golden: slide: %u wrong, %u past the box\n", wrong, holes);
    return expect(wrong == 0 && holes > 200, "sprite_at reads the paint at the moved point and nothing past the box");
}

} // namespace

int check_slide(GpuContext& gpu, const mesh_golden::Baked& baked) {
    Stage s(8);
    render::MaterialSet set;
    if (!expect(open(s, gpu, baked, set), "the stage of the slide is ready")) return 1;
    const uint32_t box = baked.table.index_of("box");
    const float tex = field_golden::TEX;
    bool ok = true;
    for (const float shift : {8.0f, -8.0f}) {
        render::ShapeMaterial units = use(set, "slide");
        units.params.value[0] = shift;
        render::ShapeMaterial texels = units;
        texels.params.value[0] = shift / 8;
        ok = slid(gpu, s, box, units, shift, render::paint_gradient({-16, 0}, 0x203040ff, {16, 0}, 0xffe080ff),
                  render::paint_gradient({-16 - shift, 0}, 0x203040ff, {16 - shift, 0}, 0xffe080ff)) && ok;
        ok = slid(gpu, s, box, texels, shift, render::paint_texture(0, -16, -10, 32, 20, 0, 0, tex, tex),
                  render::paint_texture(0, -16 - shift, -10, 32, 20, 0, 0, tex, tex)) && ok;
    }
    return ok ? 0 : 1;
}

int check_box(GpuContext& gpu, const mesh_golden::Baked& baked) {
    Stage s(8);
    render::MaterialSet set;
    if (!expect(open(s, gpu, baked, set), "the stage of the box is ready")) return 1;
    if (!expect(both(s, baked.table.index_of("box"), render::paint_solid(0xffffffff), use(set, "box")), "boxes are taken"))
        return 1;
    const std::vector<uint8_t> px = picture(gpu, s, SIDE, SIDE);
    uint32_t wrong = 0;
    for (const uint32_t left : {8u, 56u})
        for (uint32_t y = 15; y < 33; ++y)
            for (uint32_t x = left + 1; x < left + 31; ++x) {
                const double u = (x + 0.5 - left) / 32, v = (y + 0.5 - 14) / 20;
                const uint8_t want[3] = {static_cast<uint8_t>(std::lround(field_golden::encoded(u) * 255)),
                                         static_cast<uint8_t>(std::lround(field_golden::encoded(v) * 255)), 0};
                wrong += near(px, x, y, want) ? 0u : 1u;
            }
    std::printf("shape-effect-golden: box: %u wrong\n", wrong);
    return expect(wrong == 0, "an effect sees the box of the shape as its cell") ? 0 : 1;
}

int check_aux(GpuContext& gpu, const mesh_golden::Baked& baked) {
    Stage s(8);
    render::MaterialSet set;
    if (!expect(open(s, gpu, baked, set), "the stage of the second texture is ready")) return 1;
    const uint32_t box = baked.table.index_of("box");
    const auto wrong = [&](const render::ShapePaint& fill, double unit_x, double unit_y, double from = 0) {
        if (!expect(both(s, box, fill, use(set, "tiled")), "tiled boxes are taken")) return 1u;
        const std::vector<uint8_t> px = picture(gpu, s, SIDE, SIDE);
        uint32_t count = 0;
        for (const uint32_t left : {8u, 56u})
            for (uint32_t y = 15; y < 33; ++y)
                for (uint32_t x = left + 1; x < left + 31; ++x) {
                    const auto u = static_cast<uint32_t>((x + 0.5 - left - from) / unit_x + TILE_W * 2) % TILE_W;
                    const auto v = static_cast<uint32_t>((y + 0.5 - 14) / unit_y) % TILE_H;
                    count += near(px, x, y, &TILE[(v * TILE_W + u) * 4]) ? 0u : 1u;
                }
        return count;
    };
    const uint32_t plain = wrong(render::paint_solid(0xffffffff), 1, 1);
    const uint32_t textured = wrong(render::paint_texture(0, -16, -10, 32, 20, 1, 1, 3, 2), 32.0 / 3, 10) +
                              wrong(render::paint_texture(0, 0, -10, 12, 20, 1, 1, 3, 2), 4, 10, 16);
    s.clear();
    if (!expect(s.fields.push(s.draws, 0, render::field_rect({}, 80, 10), {{88, 24}}, {}, use(set, "seam")) && s.close(176, 48),
                "a wide field is taken"))
        return 1;
    const std::vector<uint8_t> wide = picture(gpu, s, 176, 48);
    uint32_t seams = 0;
    for (uint32_t x = 1; x < 159 && !wide.empty(); ++x) {
        const uint8_t* at = &wide[(24 * 176 + 8 + x) * 4];
        const int side = x % SEAM_W == 0 ? 255 : 0;
        seams += at[0] == side && at[1] == 255 && at[2] == side ? 0u : 1u;
    }
    std::printf("shape-effect-golden: aux: %u wrong, %u over a texture, %u over a seam\n", plain, textured, seams);
    return expect(plain + textured + seams == 0 && !wide.empty(), "the second texture repeats from the corner of the cell") ? 0 : 1;
}

int check_colour(GpuContext& gpu, const mesh_golden::Baked& baked) {
    constexpr WGPUTextureFormat FORMAT = WGPUTextureFormat_RGBA8UnormSrgb;
    Stage s(8), linear(8);
    render::MaterialSet set, linear_set;
    if (!expect(open(s, gpu, baked, set) && open(linear, gpu, baked, linear_set, FORMAT), "the stages of colours are ready"))
        return 1;
    const uint32_t box = baked.table.index_of("box");
    const auto drawn = [&](Stage& stage, const render::ShapeMaterial& m, WGPUTextureFormat format) {
        stage.clear();
        const render::ShapePaint white = render::paint_solid(0xffffffff);
        const render::ShapeStyle style{.fill = white, .stroke = 3, .stroke_rgba = 0x4080c0ff};
        const bool taken = expect(stage.meshes.push(stage.draws, 0, box, {{24.3f, 24.4f}}, white, true, m) &&
                                      stage.fields.push(stage.draws, 0, render::field_rect({}, 16, 10), {{72.3f, 24.4f}}, style, m) &&
                                      stage.close(SIDE, SIDE), "coloured boxes are taken");
        return taken ? picture(gpu, stage, SIDE, SIDE, format) : std::vector<uint8_t>{};
    };
    render::ShapeMaterial glow = use(set, "glow");
    glow.params.value[0] = 32.0f / 255;
    const std::vector<uint8_t> lit = drawn(s, glow, WGPUTextureFormat_RGBA8Unorm);
    const std::vector<uint8_t> loud = drawn(linear, use(linear_set, "loud"), FORMAT);
    const uint8_t want[3] = {static_cast<uint8_t>(field_golden::CLEAR[0] + 32), field_golden::CLEAR[1], field_golden::CLEAR[2]};
    bool ok = expect(near(lit, 24, 24, want) && near(lit, 72, 24, want), "an additive effect adds to what is behind");
    ok = expect(!loud.empty() && loud == drawn(linear, use(linear_set, "meek"), FORMAT), "a colour above its alpha is brought down to it") && ok;
    return ok ? 0 : 1;
}

int check_edges(GpuContext& gpu, const mesh_golden::Baked& baked) {
    constexpr uint32_t COLUMNS = 8, STEP = 48, ROOM = COLUMNS * COLUMNS, WIDE = COLUMNS * STEP;
    Stage s(ROOM);
    render::MaterialSet set;
    if (!expect(open(s, gpu, baked, set), "the stage of edges is ready")) return 1;
    std::vector<uint8_t> px[2];
    for (const uint32_t with : {0u, 1u}) {
        s.clear();
        for (uint32_t i = 0; i < ROOM; ++i) {
            const auto n = static_cast<float>(i);
            const render::ShapePlace place{{static_cast<float>(i % COLUMNS * STEP) + 24.03f + n * 0.013f,
                                            static_cast<float>(i / COLUMNS * STEP) + 24.07f + n * 0.011f}};
            const render::ShapePaint fill =
                render::paint_texture(0, -16 - n * 0.37f, -10 - n * 0.23f, 33 + n * 0.71f, 21 + n * 0.53f, 1, 1, 1, 1);
            if (!s.meshes.push(s.draws, 0, baked.table.index_of("box"), place, fill, true,
                               with == 0 ? render::ShapeMaterial{} : use(set, "keep")))
                return expect(false, "textured boxes are taken") ? 0 : 1;
        }
        if (!expect(s.close(WIDE, WIDE), "textured boxes are uploaded")) return 1;
        px[with] = picture(gpu, s, WIDE, WIDE);
    }
    uint32_t wrong = 0;
    for (std::size_t i = 0; i < std::min(px[0].size(), px[1].size()); ++i) wrong += std::abs(int{px[0][i]} - int{px[1][i]}) > 1 ? 1u : 0u;
    std::printf("shape-effect-golden: edges: %u wrong\n", wrong);
    return expect(!px[0].empty() && wrong == 0, "a pixel on the edge of the box keeps its paint") ? 0 : 1;
}

} // namespace shape_effect_golden
