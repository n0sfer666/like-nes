#include <cstdio>
#include <optional>
#include <string>
#include <vector>

#include "bundle_view.hpp"
#include "gpu.hpp"
#include "material_set.hpp"
#include "offscreen.hpp"
#include "picture.hpp"
#include "platform_args.hpp"
#include "platform_fs.hpp"
#include "platform_io.hpp"
#include "quad_batch.hpp"

namespace {

struct Bundle {
    platform::MappedFile file;
    asset::BundleView view;

    bool open(const char* name) {
        return file.open(platform::exe_dir() + "/" + name) && view.open(file.data(), file.size(), false);
    }
};

struct Scene {
    std::vector<render::Quad> quads;
    std::vector<render::QuadParams> params;
    std::vector<render::QuadRun> runs;

    void add(uint32_t material, const render::QuadParams& values) {
        const uint32_t at = static_cast<uint32_t>(quads.size());
        const float side = static_cast<float>(SIDE);
        quads.push_back({.x = side * static_cast<float>(at), .w = side, .h = side, .tw = side, .th = side});
        params.push_back(values);
        runs.push_back({.first = at, .count = 1, .texture = 0, .material = material, .params = at});
    }
};

bool add_effect(Scene& scene, const render::MaterialSet& set, const char* name, const char* param, float value) {
    // docs:begin(params)
    const std::optional<uint32_t> material = set.find(name);
    if (!material) return false;
    const std::optional<uint32_t> slot = set.slot(*material, param);
    if (!slot) return false;
    render::QuadParams values = set.defaults(*material);
    values.value[*slot] = value;
    // docs:end(params)
    scene.add(*material, values);
    return true;
}

bool add_dissolve(Scene& scene, const render::MaterialSet& library) {
    const std::optional<uint32_t> material = library.find("dissolve");
    if (!material) return false;
    const std::optional<uint32_t> threshold = library.slot(*material, "threshold");
    const std::optional<uint32_t> edge = library.slot(*material, "edge");
    if (!threshold || !edge) return false;
    render::QuadParams values = library.defaults(*material);
    values.value[*threshold] = 0.5f;
    values.value[*edge] = 0.0f;
    scene.add(*material, values);
    return true;
}

bool add_sprite(render::QuadRenderer& renderer) {
    std::vector<uint8_t> pixels;
    for (uint32_t i = 0; i < SIDE * SIDE; ++i) pixels.insert(pixels.end(), SPRITE.begin(), SPRITE.end());
    return renderer.add_texture(pixels.data(), SIDE, SIDE);
}

bool draw(const GpuContext& gpu, render::QuadRenderer& renderer) {
    if (!renderer.init(gpu.device, gpu.queue, WGPUTextureFormat_RGBA8Unorm, CELLS) || !add_sprite(renderer))
        return false;
    // docs:begin(load)
    Bundle game;
    Bundle library;
    if (!game.open("game.bundle") || !library.open("library.bundle")) return false;
    render::MaterialSet game_effects;
    render::MaterialSet library_effects;
    if (!renderer.add_materials(game.view, game_effects, &library.view)) return false;
    if (!renderer.add_materials(library.view, library_effects)) return false;
    // docs:end(load)
    Scene scene;
    scene.add(render::NO_MATERIAL, {});
    if (!add_effect(scene, game_effects, "scanlines", "strength", 0.5f)) return false;
    if (!add_effect(scene, game_effects, "melt", "threshold", 0.5f)) return false;
    if (!add_dissolve(scene, library_effects)) return false;
    // docs:begin(draw)
    if (!renderer.upload(scene.quads, SIDE * CELLS, SIDE, scene.params)) return false;
    const std::vector<uint8_t> pixels = draw_offscreen(gpu, renderer, scene.runs, SIDE * CELLS, SIDE);
    // docs:end(draw)
    return picture_matches(pixels);
}

} // namespace

int main(int argc, char** argv) {
    platform::Args args(argc, argv);
    GpuContext gpu;
    if (!gpu.init(nullptr)) {
        std::printf("sdk-materials: FAIL: no GPU adapter\n");
        return 1;
    }
    render::QuadRenderer renderer;
    const bool ok = draw(gpu, renderer);
    renderer.shutdown();
    gpu.shutdown();
    std::printf("sdk-materials: %s\n", ok ? "PASS" : "FAIL");
    return ok ? 0 : 1;
}
