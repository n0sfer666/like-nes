#include <algorithm>
#include <cstdio>
#include <cstring>
#include <vector>

#include "golden_target.hpp"
#include "platform_args.hpp"
#include "trim_golden.hpp"
#include "trim_meshes.hpp"

namespace trim_golden {
namespace {

using render::Quad;
using render::QuadRun;

constexpr uint64_t OWNERS[] = {SHEET, SHEET + 1};
constexpr uint64_t MASKS[] = {SHEET + 1, SHEET};

bool same_pictures(GpuContext& gpu, const Assets& assets, Stage& whole, Stage& cut, Stage& mask,
                   WGPUTextureFormat format, const char* name) {
    bool ok = true;
    for (const Pose& pose : UPRIGHT) {
        const std::vector<Quad> q = quads(assets, pose);
        const QuadRun sheet{0, static_cast<uint32_t>(q.size()), 0}, solid{0, sheet.count, 1};
        const std::vector<uint8_t> want = shoot(gpu, whole, q, {&sheet, 1}, format);
        const uint32_t bad = apart(want, shoot(gpu, cut, q, {&sheet, 1}, format));
        const uint32_t rect = painted(shoot(gpu, whole, q, {&solid, 1}, format));
        const uint32_t mesh = painted(shoot(gpu, mask, q, {&solid, 1}, format));
        const uint32_t seen = painted(want);
        std::printf("trim-golden: %s, scale %.2f + %.2f, %.0f deg: %u mismatched; pixels: seen %u, mesh %u, rectangle %u\n",
                    name, pose.scale, pose.shift, pose.degrees, bad, seen, mesh, rect);
        ok = expect(bad == 0, "a trimmed picture equals the whole one") && ok;
        ok = expect(seen > 0 && mesh >= seen && mesh < rect * 7 / 10, "the mesh paints less than the rectangle") && ok;
    }
    return ok;
}

bool turned_pictures(GpuContext& gpu, const Assets& assets, Stage& whole, Stage& cut, WGPUTextureFormat format,
                     const char* name) {
    bool ok = true;
    for (Pose pose : TURNED) {
        uint32_t edge = 0, inner = 0, seen = 0;
        for (uint32_t turn = 0; turn < TURNS; ++turn) {
            pose.degrees = static_cast<float>(turn * 12) + 0.3f;
            const std::vector<Quad> q = quads(assets, pose);
            const QuadRun sheet{0, static_cast<uint32_t>(q.size()), 0};
            const std::vector<uint8_t> want = shoot(gpu, whole, q, {&sheet, 1}, format);
            const std::vector<uint8_t> got = shoot(gpu, cut, q, {&sheet, 1}, format);
            if (!expect(!want.empty() && want.size() == got.size(), "a turned picture is drawn")) return false;
            for (std::size_t i = 0; i < want.size(); i += 4) {
                const bool drawn = std::memcmp(&want[i], CLEAR, 4) != 0;
                seen += drawn ? 1 : 0;
                if (std::memcmp(&want[i], &got[i], 4) == 0) continue;
                ++(drawn && std::memcmp(&got[i], CLEAR, 4) != 0 ? inner : edge);
            }
        }
        std::printf("trim-golden: %s, scale %.2f, %u turns: seen %u, other texel %u, edge %u\n", name, pose.scale,
                    TURNS, seen, inner, edge);
        ok = expect(inner == 0, "a turned mesh shows the same texels") && ok;
        ok = expect(seen > 0 && edge <= seen / 10000, "a turned mesh keeps the edge but for single pixels") && ok;
    }
    return ok;
}

bool fallbacks(GpuContext& gpu, const Assets& assets, Stage& whole, Stage& mask, WGPUTextureFormat format) {
    std::vector<Quad> q = quads(assets, TRIPLED);
    const auto count = static_cast<uint32_t>(q.size());
    for (uint32_t i = 0; i < count; ++i)
        if (i % 2 == 0) q[i].trim = static_cast<uint16_t>(assets.trims.rows().size() + 1 + i);
        else q[i].tw -= 1;
    const QuadRun solid{0, count, 1};
    bool ok = expect(apart(shoot(gpu, whole, q, {&solid, 1}, format), shoot(gpu, mask, q, {&solid, 1}, format)) == 0,
                     "a mesh of another cell or past the table leaves the rectangle");
    q = quads(assets, TRIPLED);
    const auto trimmed_rows = [&](std::span<const QuadRun> runs) {
        const std::vector<uint8_t> rect = shoot(gpu, whole, q, runs, format), mesh = shoot(gpu, mask, q, runs, format);
        uint32_t rows = 0;
        if (!expect(!rect.empty() && rect.size() == mesh.size(), "the runs are drawn")) return UINT32_MAX;
        for (uint32_t n = 0; n < CELLS; ++n) {
            const std::size_t bytes = std::size_t{SLOT} * W * 4;
            if (std::memcmp(&rect[n * bytes], &mesh[n * bytes], bytes) != 0) rows |= 1u << n;
        }
        return rows;
    };
    const QuadRun effect[] = {{0, 8, 1}, {8, 8, 1, mask.material}, {16, 8, 1}, {24, 8, 1}};
    ok = expect(trimmed_rows(effect) == 0b01101, "only a sprite with an effect keeps the rectangle") && ok;
    const std::vector<uint8_t> bytes = shared(assets);
    framework::graphics::TrimTable table;
    constexpr uint64_t BOTH[] = {SHEET + 2, SHEET, SHEET + 1};
    if (!expect(table.open(bytes.data(), bytes.size()) && framework::graphics::load_trims(mask.quads, table, BOTH),
                "meshes of two textures load"))
        return false;
    const QuadRun split[] = {{0, 24, 1}, {24, 8, 1}, {32, 8, 1}}, right[] = {{0, 24, 1}, {24, 8, 2}, {32, 8, 2}};
    ok = expect(trimmed_rows(split) == 0b10111, "a mesh of another texture leaves the rectangle") && ok;
    ok = expect(trimmed_rows(right) == 0b01111, "a mesh of the second texture trims its sprite") && ok;
    ok = expect(trimmed_rows({&solid, 1}) == 0, "one foreign mesh in a run leaves its rectangles") && ok;
    constexpr uint64_t UNLISTED[] = {SHEET + 2, SHEET, SHEET + 3};
    ok = expect(framework::graphics::load_trims(mask.quads, table, UNLISTED) && trimmed_rows(split) == 0b10111 &&
                    trimmed_rows({&solid, 1}) == 0,
                "a mesh of an unlisted texture in a run leaves its rectangles") && ok;
    return expect(framework::graphics::load_trims(mask.quads, assets.trims, MASKS), "the meshes come back") && ok;
}

bool controls(GpuContext& gpu, const Assets& assets, Stage& whole, WGPUTextureFormat format) {
    const std::vector<uint8_t> bytes = spoiled(assets);
    framework::graphics::TrimTable table;
    Stage broken;
    if (!expect(table.open(bytes.data(), bytes.size()) && broken.init(gpu, assets, format) &&
                    framework::graphics::load_trims(broken.quads, table, OWNERS),
                "the spoiled mesh loads"))
        return false;
    const std::vector<Quad> q = quads(assets, TRIPLED);
    const QuadRun sheet{0, static_cast<uint32_t>(q.size()), 0};
    const uint32_t bad =
        apart(shoot(gpu, whole, q, {&sheet, 1}, format), shoot(gpu, broken, q, {&sheet, 1}, format));
    std::printf("trim-golden: control: a mesh of half the width loses %u pixel(s)\n", bad);
    constexpr uint64_t STRANGERS[] = {SHEET + 5, SHEET + 6, SHEET + 7};
    const bool ok = expect(bad > 1000, "a mesh that hides texels is seen") &&
                    expect(framework::graphics::load_trims(broken.quads, table, STRANGERS) &&
                               apart(shoot(gpu, whole, q, {&sheet, 1}, format),
                                     shoot(gpu, broken, q, {&sheet, 1}, format)) == 0,
                           "a mesh of an unknown texture is never drawn");
    broken.quads.load_trims({});
    const bool cleared = painted(golden_target::render(gpu, broken.quads, {&sheet, 1}, W, H, CLEAR, format)) == 0;
    return expect(cleared, "new meshes wait for the next upload") &&
           expect(apart(shoot(gpu, whole, q, {&sheet, 1}, format), shoot(gpu, broken, q, {&sheet, 1}, format)) == 0,
                  "without meshes the numbers mean nothing") &&
           ok;
}

bool target(GpuContext& gpu, const Assets& assets, WGPUTextureFormat format, const char* name) {
    Stage whole, cut, mask;
    if (!expect(whole.init(gpu, assets, format) && cut.init(gpu, assets, format) &&
                    mask.init(gpu, assets, format) &&
                    framework::graphics::load_trims(cut.quads, assets.trims, OWNERS) &&
                    framework::graphics::load_trims(mask.quads, assets.trims, MASKS),
                "the stages are ready"))
        return false;
    bool ok = same_pictures(gpu, assets, whole, cut, mask, format, name);
    ok = fallbacks(gpu, assets, whole, mask, format) && ok;
    ok = stretched(gpu, assets, whole, cut, format) && ok;
    ok = even_ties(gpu, assets, whole, format) && ok;
    ok = turned_pictures(gpu, assets, whole, cut, format, name) && ok;
    return controls(gpu, assets, whole, format) && ok;
}

} // namespace
} // namespace trim_golden

int main(int argc, char** argv) {
    platform::Args utf8_argv(argc, argv);
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    trim_golden::Assets assets;
    GpuContext gpu;
    if (!trim_golden::bake(assets) || !gpu.init(nullptr)) {
        std::printf("trim-golden: FAIL: no assets or no GPU adapter\n");
        return 1;
    }
    bool ok = trim_golden::draw_paths(assets);
    ok = trim_golden::target(gpu, assets, WGPUTextureFormat_RGBA8Unorm, "unorm") && ok;
    ok = trim_golden::target(gpu, assets, WGPUTextureFormat_RGBA8UnormSrgb, "srgb") && ok;
    gpu.shutdown();
    if (!ok) return 1;
    std::printf("trim-golden: PASS\n");
    return 0;
}
