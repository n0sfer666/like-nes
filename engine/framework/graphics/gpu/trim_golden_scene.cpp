#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <numbers>

#include "cel_quads.hpp"
#include "layer_quads.hpp"
#include "premultiply.hpp"
#include "section_format.hpp"
#include "trim_bake.hpp"
#include "trim_golden.hpp"

namespace trim_golden {
namespace {

using namespace framework::graphics;

constexpr TrimCell CELL[CELLS] = {{0, 0, 32, 32}, {32, 0, 40, 24}, {0, 32, 24, 32}, {32, 32, 8, 8}, {48, 32, 13, 17}};

bool seen(uint32_t cell, int x, int y) {
    switch (cell) {
    case 0: return std::abs(2 * x - 31) + std::abs(2 * y - 31) <= 31;
    case 1: return x >= y && x < 38 - y / 2;
    case 2: return (x < 6 && y < 9) || (x > 15 && y > 20) || std::abs(x - y) < 2;
    case 3: return false;
    default: return x == 12 && y == 16;
    }
}

void put(std::vector<uint8_t>& px, uint32_t x, uint32_t y, const uint8_t (&rgba)[4]) {
    std::memcpy(&px[(std::size_t{y} * SHEET_W + x) * 4], rgba, 4);
}

} // namespace

bool expect(bool ok, const char* what) {
    if (!ok) std::printf("trim-golden: FAIL: %s\n", what);
    return ok;
}

bool bake(Assets& out) {
    out.sheet.assign(std::size_t{SHEET_W} * SHEET_H * 4, 0);
    out.solid.assign(out.sheet.size(), 255);
    for (uint32_t c = 0; c < CELLS; ++c)
        for (uint32_t y = 0; y < CELL[c].h; ++y)
            for (uint32_t x = 0; x < CELL[c].w; ++x)
                if (seen(c, static_cast<int>(x), static_cast<int>(y)))
                    put(out.sheet, CELL[c].x + x, CELL[c].y + y,
                        {static_cast<uint8_t>(x * 6), static_cast<uint8_t>(y * 7), static_cast<uint8_t>(60 * c),
                         static_cast<uint8_t>((x + y) % 3 == 0 ? 1 : 255 - x)});
    asset::premultiply_rgba8(out.sheet);
    std::vector<TrimRow> rows;
    const TrimImage image{out.sheet, SHEET_W, SHEET_H};
    for (uint32_t c = 0; c <= CELLS; ++c) {
        TrimRow row;
        TrimCount count;
        if (!expect(trim_cell(image, c < CELLS ? CELL[c] : TrimCell{0, 0, SHEET_W, SHEET_H}, row, count),
                    "every cell is worth a mesh"))
            return false;
        row.texture_guid = SHEET;
        rows.push_back(row);
    }
    std::string error;
    return expect(bake_trims(rows, out.section, error) && out.trims.open(out.section.data(), out.section.size()),
                  "the section bakes and opens");
}

std::vector<uint8_t> spoiled(const Assets& assets) {
    std::vector<uint8_t> bytes = assets.section;
    const std::size_t at = sizeof(framework::core::SectionHeader);
    TrimRow row;
    std::memcpy(&row, bytes.data() + at, sizeof(row));
    for (TrimPoint& p : row.points) p.x = static_cast<uint16_t>(p.x / 2);
    std::memcpy(bytes.data() + at, &row, sizeof(row));
    return bytes;
}

std::vector<uint8_t> shared(const Assets& assets) {
    std::vector<uint8_t> bytes = assets.section;
    TrimRow row;
    const std::size_t at = sizeof(framework::core::SectionHeader) + 3 * sizeof(row);
    std::memcpy(&row, bytes.data() + at, sizeof(row));
    ++row.texture_guid;
    std::memcpy(bytes.data() + at, &row, sizeof(row));
    return bytes;
}

std::vector<render::Quad> quads(const Assets& assets, const Pose& pose) {
    std::vector<render::Quad> out;
    const float turn = pose.degrees * std::numbers::pi_v<float> / 180;
    const bool square = std::fmod(pose.degrees, 90.0f) == 0;
    for (uint32_t c = 0; c < CELLS; ++c)
        for (uint32_t flip = 0; flip < 8; ++flip) {
            const TrimCell& cell = CELL[c];
            const bool lying = (flip & SPRITE_FLIP_D) != 0;
            render::Quad q;
            q.w = static_cast<float>(lying ? cell.h : cell.w) * pose.scale;
            q.h = static_cast<float>(lying ? cell.w : cell.h) * pose.scale;
            q.x = static_cast<float>(flip * SLOT + SLOT / 2) - std::floor(q.w / 2) + pose.shift;
            q.y = static_cast<float>(c * SLOT + SLOT / 2) - std::floor(q.h / 2) + pose.shift;
            q.tx = static_cast<float>(cell.x);
            q.ty = static_cast<float>(cell.y);
            q.tw = static_cast<float>(cell.w);
            q.th = static_cast<float>(cell.h);
            q.flip = static_cast<uint16_t>(flip);
            q.trim = assets.trims.find(SHEET, cell.x, cell.y, cell.w, cell.h);
            q.dx = square ? std::round(std::cos(turn)) : std::cos(turn);
            q.dy = square ? std::round(std::sin(turn)) : std::sin(turn);
            out.push_back(q);
        }
    return out;
}

bool draw_paths(const Assets& assets) {
    const uint16_t arrow = assets.trims.find(SHEET, 32, 0, 40, 24), whole = assets.trims.whole(SHEET, SHEET_W, SHEET_H);
    render::Quad q;
    const ClipCel packed{32, 0, 24, 40, 0, 0, 0, 0, CLIP_CEL_ROTATED, arrow};
    bool ok = expect(cel_quad(packed, {}, {SHEET_W, SHEET_H, whole}, q) && arrow != NO_TRIM && q.trim == arrow &&
                         q.tx == 32 && q.ty == 0 && q.tw == 40 && q.th == 24,
                     "a cel packed lying down names the mesh of the cell it samples");
    Sprite storage[2];
    uint64_t keys[2];
    Batch batches[1];
    SpriteList list(storage, keys, 2);
    Sprite sprite;
    sprite.half = {fix32::from_int(8), fix32::from_int(8)};
    list.push(sprite);
    render::Quad placed[2];
    render::QuadRun runs[2];
    const TextureSize size{SHEET_W, SHEET_H, whole};
    const QuadStats st = layer_quads(list, {batches, list.build(batches, 1)}, framework::tilemap::VisualMap{}, {&size, 1},
                                     placed, runs);
    return expect(st.quads == 1 && whole != NO_TRIM && placed[0].trim == whole && placed[0].tw == SHEET_W,
                  "a sprite of a whole picture takes the mesh of the picture") &&
           ok;
}

} // namespace trim_golden
