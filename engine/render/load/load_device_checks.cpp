#include <algorithm>
#include <chrono>
#include <cstdio>
#include <string>
#include <vector>

#include "load_checks.hpp"
#include "load_device.hpp"
#include "load_measure.hpp"
#include "load_overdraw.hpp"
#include "load_prices.hpp"
#include "load_scene.hpp"

namespace renderload::checks {
namespace {

constexpr uint32_t W = 320, H = 180;

std::vector<uint8_t> count_on_cpu(const std::vector<render::Quad>& quads) {
    std::vector<uint8_t> counts(size_t{W} * H);
    const auto clip = [](float v, uint32_t top) {
        return static_cast<uint32_t>(std::clamp(v, 0.0f, static_cast<float>(top)));
    };
    for (const render::Quad& q : quads)
        for (uint32_t y = clip(q.y, H); y < clip(q.y + q.h, H); ++y)
            for (uint32_t x = clip(q.x, W); x < clip(q.x + q.w, W); ++x) {
                uint8_t& c = counts[size_t{y} * W + x];
                if (c != 255) ++c;
            }
    return counts;
}

void matches_cpu(const GpuContext& gpu, const std::vector<render::Quad>& quads, const char* what) {
    const auto gpu_counts = count_overdraw(gpu, quads, W, H);
    check(gpu_counts && gpu_counts->counts == count_on_cpu(quads), what);
}

void overdraw_matches_cpu(const GpuContext& gpu) {
    render::Quad inside, outside;
    inside.x = 10;
    inside.y = 20;
    inside.w = 7;
    inside.h = 5;
    outside.x = -4;
    outside.y = 170;
    outside.w = 50;
    outside.h = 40;
    matches_cpu(gpu, {inside, outside, inside}, "overdraw of plain quads equals the CPU count");
    const std::vector<render::Quad> scene = build_scene_quads(W, H, 7).quads;
    const auto counted = summarize_overdraw(count_on_cpu(scene));
    check(scene.size() == SCENE_QUADS && counted.mean > FAR_LAYERS + 2, "the scene covers the screen");
    matches_cpu(gpu, scene, "overdraw of the scene equals the CPU count");
    matches_cpu(gpu, std::vector<render::Quad>(300, inside), "a full counter stays full");
    check(!count_overdraw(gpu, {}, W, H), "nothing to count is not a zero map");
}

void overdraw_follows_rotation(const GpuContext& gpu) {
    render::Quad lying;
    lying.x = 10;
    lying.y = 20;
    lying.w = 7;
    lying.h = 5;
    render::Quad standing = lying;
    standing.x = 11;
    standing.y = 19;
    standing.w = 5;
    standing.h = 7;
    render::Quad turned = lying;
    turned.dx = 0;
    turned.dy = 1;
    const auto quarter = count_overdraw(gpu, std::vector{turned}, W, H);
    check(quarter && quarter->counts == count_on_cpu({standing}), "a quarter turn stands the quad up");

    render::Quad slanted;
    slanted.x = 100;
    slanted.y = 60;
    slanted.w = 100;
    slanted.h = 60;
    slanted.dx = 0.6f;
    slanted.dy = 0.8f;
    const auto counted = count_overdraw(gpu, std::vector{slanted}, W, H);
    const double area = counted ? counted->mean * W * H : 0.0;
    check(area > 5940.0 && area < 6060.0, "a slanted quad keeps its area");
}

void scene_is_timed(const Device& device) {
    Scene scene;
    check(scene.init(device.gpu, W, H), "the scene starts");
    check(scene.lights() == 5, "the scene has five lights");
    PassTimer timer;
    if (device.timestamps)
        check(timer.init(device.gpu.device, device.gpu.queue,
                         static_cast<uint32_t>(Scene::PASSES.size()), 300), "the GPU clock is calibrated");
    bool complete = true;
    const DrawFrame draw = [&](PassTimer& t) {
        submit(device.gpu, [&](WGPUCommandEncoder enc) { complete &= scene.draw(enc, t, 0); });
    };
    timer.begin_frame();
    draw(timer);
    check(complete, "every run of the scene is drawn");
    if (!device.timestamps) {
        std::vector<uint64_t> ticks;
        check(!timer.read(ticks) && ticks.empty(), "no timestamps gives no ticks");
        std::printf("  note: this adapter has no timestamps, pass times are not checked\n");
        return;
    }
    std::vector<Measured> measured;
    const std::vector<DrawFrame> twice = {draw, draw};
    const auto start = std::chrono::steady_clock::now();
    const bool ok = measure_in_turn(timer, twice, timer.ns_per_tick(), 5, measured);
    check(ok && measured.size() == 2, "both loads are measured in turn");
    const double wall_ms = std::chrono::duration<double, std::milli>(
                               std::chrono::steady_clock::now() - start).count();
    for (const Measured& m : measured) {
        double least = 0, most = 0;
        for (const Samples& pass : m.passes) {
            least += pass.percentile(0);
            most += pass.percentile(100);
        }
        check(most > 0 && least <= m.frame.percentile(0) * 1.001, "passes add up to the frame");
        check(m.frame.percentile(50) * 3 < wall_ms, "GPU time fits into the time that passed");
        check(m.passes.size() == Scene::PASSES.size(), "every pass has its time");
        check(m.frame.size() + m.dropped == 5, "every frame is measured or counted as dropped");
        check(m.frame.percentile(50) > 0, "the frame takes time");
    }
}

void prices_are_measured(const Device& device) {
    if (!device.timestamps) return;
    PassTimer timer;
    check(timer.init(device.gpu.device, device.gpu.queue, PRICE_PASSES), "the price timer starts");
    std::vector<Price> prices;
    check(measure_prices(device.gpu, {W, H, 2, 1, timer}, prices) && prices.size() == 5,
          "every price is measured");
}

void lost_frames_are_counted(const Device& device) {
    if (!device.timestamps) return;
    PassTimer timer;
    const Target target = make_target(device.gpu.device, 4, 4, WGPUTextureFormat_RGBA8Unorm);
    check(target && timer.init(device.gpu.device, device.gpu.queue, 1), "the empty pass starts");
    const DrawFrame empty = [&](PassTimer& t) {
        submit(device.gpu, [&](WGPUCommandEncoder enc) {
            render_pass(enc, target.view.get(), t.stamp(), [](WGPURenderPassEncoder) {});
        });
    };
    std::vector<Measured> measured;
    check(!measure_in_turn(timer, {&empty, 1}, 0.0, 5, measured),
          "frames without a time are not a measurement");
    check(measured.size() == 1 && measured[0].frame.size() == 0 && measured[0].dropped == 5,
          "every frame without a time is counted as dropped");
}

const AdapterInfo* with_own_name(const std::vector<AdapterInfo>& adapters) {
    for (const AdapterInfo& info : adapters) {
        std::vector<AdapterInfo> same_backend;
        for (const AdapterInfo& other : adapters)
            if (other.backend == info.backend) same_backend.push_back(other);
        if (pick_adapter(same_backend, info.name).result == PickResult::One) return &info;
    }
    return nullptr;
}

} // namespace

void device_checks() {
    Device refused;
    check(!open_device(refused, "no such card", nullptr), "an unknown card is refused");
    refused.gpu.shutdown();

    Device device;
    device.gpu.instance = device.gpu.create_instance();
    const std::vector<AdapterInfo> adapters = list_adapters(device.gpu);
    check(!adapters.empty(), "the machine has an adapter");
    device.gpu.shutdown();
    const AdapterInfo* const chosen = with_own_name(adapters);
    check(chosen != nullptr, "some adapter has a name of its own");
    if (!chosen) return;
    device.gpu.backend = chosen->backend;
    const bool opened = open_device(device, chosen->name, nullptr);
    check(opened, "an adapter opens by its own name");
    if (opened) {
        std::printf("  adapter: %s\n", describe(device.info).c_str());
        overdraw_matches_cpu(device.gpu);
        overdraw_follows_rotation(device.gpu);
        scene_is_timed(device);
        prices_are_measured(device);
        lost_frames_are_counted(device);
        surface_keeps_the_colors(device.gpu);
        check(device.errors.load() == 0, "no GPU validation errors");
    }
    device.gpu.shutdown();
}

} // namespace renderload::checks
