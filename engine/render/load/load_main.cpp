#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "load_device.hpp"
#include "load_report.hpp"
#include "load_scene.hpp"
#include "load_window.hpp"
#include "platform_args.hpp"
#include "render_capture.hpp"

namespace {

using namespace renderload;

constexpr uint32_t W = 1920, H = 1080;
constexpr uint32_t PAUSE_MS = 1000, SCENE_FRAMES = 200, PRICE_FRAMES = 20;
constexpr uint32_t PRICE_ROUNDS = 3;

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

bool report_times(const Device& device, Scene& scene) {
    if (!device.timestamps) {
        std::fputs(no_gpu_time_text().c_str(), stdout);
        return true;
    }
    const GpuContext& gpu = device.gpu;
    PassTimer timer;
    if (!timer.init(gpu.device, gpu.queue, static_cast<uint32_t>(Scene::PASSES.size()))) return false;
    uint32_t tick = 0;
    bool complete = true;
    const DrawFrame draw = [&](PassTimer& t) {
        submit(gpu, [&](WGPUCommandEncoder enc) { complete &= scene.draw(enc, t, tick++); });
    };
    PriceRequest request{W, H, PRICE_FRAMES, PRICE_ROUNDS, 0};
    if (!calibrate(timer, draw, PAUSE_MS, request.ns_per_tick)) {
        std::fprintf(stderr, "[load] the GPU clock is not steady, pass times cannot be trusted\n");
        return false;
    }
    std::printf("[load] GPU clock: %.5f ns per tick against the CPU clock\n", request.ns_per_tick);
    std::vector<Measured> measured;
    if (!measure_in_turn(timer, {&draw, 1}, request.ns_per_tick, SCENE_FRAMES, measured) ||
        !complete) {
        std::fprintf(stderr, "[load] the scene frames could not be measured\n");
        return false;
    }
    std::fputs(passes_text(Scene::PASSES, measured[0]).c_str(), stdout);
    std::vector<Price> prices;
    if (!measure_prices(gpu, request, prices)) {
        std::fprintf(stderr, "[load] the price list could not be measured\n");
        return false;
    }
    std::fputs(prices_text(prices).c_str(), stdout);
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
    Scene scene;
    if (!scene.init(device.gpu, W, H)) return 1;
    std::printf("[load] scene: %ux%u, %u layers, %u sprites, %u lights, 2 blurs\n", W, H,
                FAR_LAYERS + NEAR_LAYERS, SPRITES, scene.lights());
    const bool timed = report_times(device, scene);
    const bool counted = report_overdraw(device, options.overdraw_map);
    return timed && counted && device.errors.load() == 0 && !device.gpu.device_lost.load() ? 0 : 1;
}

} // namespace

int main(int argc, char** argv) {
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
