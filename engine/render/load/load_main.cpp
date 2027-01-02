#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "load_device.hpp"
#include "load_effects.hpp"
#include "load_report.hpp"
#include "load_scene.hpp"
#include "load_shape_prices.hpp"
#include "load_window.hpp"
#include "platform_args.hpp"
#include "render_capture.hpp"

namespace {

using namespace renderload;

constexpr uint32_t W = 1920, H = 1080;
constexpr uint32_t PAUSE_MS = 1000, SCENE_FRAMES = 200, PRICE_FRAMES = 20;
constexpr uint32_t PRICE_ROUNDS = 3, EFFECT_ROUNDS = 5;

struct Options {
    std::string adapter;
    std::string overdraw_map;
    WGPUBackendType backend = WGPUBackendType_Undefined;
    bool window = false;
};

bool parse(int argc, char** argv, Options& out) {
    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "--window") {
            out.window = true;
            continue;
        }
        if (i + 1 == argc) return false;
        const std::string value = argv[++i];
        if (arg == "--adapter") out.adapter = value;
        else if (arg == "--overdraw-map") out.overdraw_map = value;
        else if (arg != "--backend" || !backend_from_word(value, out.backend)) return false;
    }
    return !(out.window && !out.overdraw_map.empty());
}

bool start_clock(const Device& device, PassTimer& timer) {
    if (!device.timestamps) {
        std::fputs(no_gpu_time_text().c_str(), stdout);
        return true;
    }
    if (!timer.init(device.gpu.device, device.gpu.queue, PRICE_PASSES, PAUSE_MS)) {
        std::fprintf(stderr, "[load] the GPU clock is not steady, pass times cannot be trusted\n");
        return false;
    }
    std::printf("[load] GPU clock: %.5f ns per tick against the CPU clock\n", timer.ns_per_tick());
    return true;
}

bool report_scene(const GpuContext& gpu, PassTimer& timer, const char* name, SceneContent content) {
    Scene scene;
    if (!scene.init(gpu, W, H, content)) {
        std::fprintf(stderr, "[load] the %s could not be started\n", name);
        return false;
    }
    uint32_t tick = 0;
    bool complete = true;
    const DrawFrame draw = [&](PassTimer& t) {
        submit(gpu, [&](WGPUCommandEncoder enc) { complete &= scene.draw(enc, t, tick++); });
    };
    std::vector<Measured> measured;
    if (!measure_in_turn(timer, {&draw, 1}, timer.ns_per_tick(), SCENE_FRAMES, measured) || !complete) {
        std::fprintf(stderr, "[load] the %s could not be measured\n", name);
        return false;
    }
    std::fputs(passes_text(name, Scene::PASSES, measured[0]).c_str(), stdout);
    if (content == SceneContent::WithShapes)
        std::printf("[load] the shapes took %u draws\n", scene.shape_draws());
    return true;
}

bool report_prices(const GpuContext& gpu, PassTimer& timer, const char* name, PriceRound round) {
    std::vector<Price> prices;
    const bool measured = measure_rounds(gpu, {W, H, PRICE_FRAMES, PRICE_ROUNDS, timer}, round, prices);
    if (!prices.empty()) std::fputs(prices_text(name, prices).c_str(), stdout);
    if (!measured) std::fprintf(stderr, "[load] the %s could not be measured to the end\n", name);
    return measured;
}

bool report_first_effect(const GpuContext& gpu) {
    const auto ms = time_first_effect(gpu);
    if (!ms) {
        std::fprintf(stderr, "[load] the first effect of the run could not be loaded\n");
        return false;
    }
    std::printf("[load] the first effect of the run, with the spare shaders: %.1f ms of CPU time\n", *ms);
    return true;
}

bool report_effects(const Device& device) {
    EffectTimes times;
    if (!time_effects(device.gpu, EFFECT_ROUNDS, times)) {
        std::fprintf(stderr, "[load] the effects could not be loaded\n");
        return false;
    }
    std::fputs(effects_text(times).c_str(), stdout);
    return true;
}

bool report_overdraw(const Device& device, const std::string& path) {
    const auto overdraw = count_overdraw(device.gpu, build_scene_quads(W, H, 0).quads, W, H);
    if (!overdraw) return false;
    std::fputs(overdraw_text(*overdraw).c_str(), stdout);
    if (path.empty()) return true;
    if (!capture::write_png(path.c_str(), overdraw_colors(overdraw->counts), W, H)) {
        std::fprintf(stderr, "[load] could not write %s\n", path.c_str());
        return false;
    }
    std::printf("[load] overdraw map: %s\n", path.c_str());
    return true;
}

int run_offscreen(Device& device, const Options& options) {
    if (!open_device(device, options.adapter, nullptr)) return 1;
    std::printf("[load] adapter: %s\n", describe(device.info).c_str());
    std::printf("[load] scene: %ux%u, %u layers, %u sprites, %u lights, 2 blurs\n", W, H,
                FAR_LAYERS + NEAR_LAYERS, SPRITES, SCENE_LIGHTS);
    std::printf("[load] shapes: %u ribbons of %u points, %u fields, %u meshes, half of them with an effect, "
                "drawn with the near layers\n",
                SCENE_SHAPES.ribbons, RIBBON_POINTS, SCENE_SHAPES.fields, SCENE_SHAPES.meshes);
    const GpuContext& gpu = device.gpu;
    PassTimer timer;
    bool ok = start_clock(device, timer);
    const bool timed = ok && device.timestamps;
    if (timed) {
        ok &= report_scene(gpu, timer, "scene without shapes", SceneContent::Base);
        ok &= report_prices(gpu, timer, "price list", price_scene_parts);
    }
    ok &= report_overdraw(device, options.overdraw_map);
    ok &= report_first_effect(gpu);
    if (timed) {
        ok &= report_scene(gpu, timer, "scene with shapes", SceneContent::WithShapes);
        ok &= report_prices(gpu, timer, "price list of shapes", price_shapes);
    }
    ok &= report_effects(device);
    return ok && device.errors.load() == 0 && !gpu.device_lost.load() ? 0 : 1;
}

} // namespace

int main(int argc, char** argv) {
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    platform::Args utf8_argv(argc, argv);
    Options options;
    if (!parse(argc, argv, options)) {
        std::fprintf(stderr, "usage: render_load [--adapter <part of its name>] "
                             "[--backend vulkan|dx12|metal] [--window | --overdraw-map <png>]\n");
        return 2;
    }
    Device device;
    device.gpu.backend = options.backend;
    const int code = options.window ? run_window(device, options.adapter, W, H)
                                    : run_offscreen(device, options);
    device.gpu.shutdown();
    return code;
}
