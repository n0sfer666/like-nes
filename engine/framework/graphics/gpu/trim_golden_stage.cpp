#include <cstdio>

#include "golden_target.hpp"
#include "material_bake.hpp"
#include "material_set.hpp"
#include "material_source.hpp"
#include "trim_golden.hpp"

namespace trim_golden {
namespace {

constexpr uint32_t CAP = 64;

std::vector<uint8_t> cleared() {
    std::vector<uint8_t> px(std::size_t{W} * H * 4);
    for (std::size_t i = 0; i < px.size(); ++i) px[i] = CLEAR[i % 4];
    return px;
}

} // namespace

bool Stage::init(const GpuContext& gpu, const Assets& assets, WGPUTextureFormat format) {
    std::vector<uint8_t> bytes;
    mat::BakeError error;
    mat::Table table;
    render::MaterialSet set;
    if (!mat::bake_materials("material | keep | fs_keep | alpha\n", bytes, error) ||
        table.load(bytes.data(), bytes.size()) != mat::LoadResult::Ok ||
        !quads.init(gpu.device, gpu.queue, format, CAP) || !quads.add_texture(assets.sheet.data(), SHEET_W, SHEET_H) ||
        !quads.add_texture(assets.solid.data(), SHEET_W, SHEET_H) ||
        !quads.add_texture(assets.solid.data(), SHEET_W, SHEET_H) ||
        !quads.add_materials({&table, "fn fs_keep(s: Sprite) -> vec4f { return sprite_color(s); }", {}}, set))
        return false;
    material = set.find("keep").value_or(render::NO_MATERIAL);
    return material != render::NO_MATERIAL;
}

std::vector<uint8_t> shoot(GpuContext& gpu, Stage& stage, std::span<const render::Quad> quads,
                           std::span<const render::QuadRun> runs, WGPUTextureFormat format) {
    const render::QuadParams none[1];
    if (!expect(stage.quads.upload(quads, W, H, none), "quads uploaded")) return {};
    return golden_target::render(gpu, stage.quads, runs, W, H, CLEAR, format);
}

uint32_t apart(const std::vector<uint8_t>& a, const std::vector<uint8_t>& b) {
    return a.empty() || b.empty() ? UINT32_MAX : golden_target::mismatched(a, b);
}

uint32_t painted(const std::vector<uint8_t>& px) { return px.empty() ? 0 : golden_target::mismatched(px, cleared()); }

} // namespace trim_golden
