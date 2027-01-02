#include "load_window.hpp"

#include <GLFW/glfw3.h>
#include <glfw3webgpu.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <memory>

#include "load_scene.hpp"
#include "load_times.hpp"
#include "surface_frame.hpp"

namespace renderload {
namespace {

using Clock = std::chrono::steady_clock;
constexpr uint32_t FRAMES = 1800, SETTLE = 60;
constexpr double PERIOD_MS = 1000.0 / 60.0;

struct Glfw {
    bool ready = glfwInit() == GLFW_TRUE;
    ~Glfw() { if (ready) glfwTerminate(); }
};
struct CloseWindow {
    void operator()(GLFWwindow* w) const { glfwDestroyWindow(w); }
};
struct ReleaseSurface {
    void operator()(WGPUSurfaceImpl* s) const { wgpuSurfaceRelease(s); }
};

struct Pace {
    Samples interval, work;
    uint32_t missed = 0;

    void add_interval(double ms) {
        interval.add(ms);
        missed += static_cast<uint32_t>(std::max(0L, std::lround(ms / PERIOD_MS) - 1));
    }
};

double ms_between(Clock::time_point from, Clock::time_point to) {
    return std::chrono::duration<double, std::milli>(to - from).count();
}

bool print_pace(const Pace& pace) {
    if (pace.interval.size() == 0) {
        std::fprintf(stderr, "[load] the window closed before any frame was measured\n");
        return false;
    }
    std::printf("[load] window: %zu frames, interval p50 %.2f ms, p99 %.2f ms, missed 60 Hz %u\n",
                pace.interval.size(), pace.interval.percentile(50), pace.interval.percentile(99),
                pace.missed);
    std::printf("[load] window: CPU work p50 %.2f ms, p99 %.2f ms\n", pace.work.percentile(50),
                pace.work.percentile(99));
    return true;
}

bool run_frames(GLFWwindow* window, Device& device, const SurfaceSpec& spec, Scene& scene,
                const Fullscreen& blit, WGPUBindGroup group, Pace& pace) {
    PassTimer no_timer;
    bool warned = false;
    Clock::time_point previous;
    uint32_t drawn = 0;
    for (uint32_t i = 0; i < SETTLE + FRAMES && !glfwWindowShouldClose(window); ++i) {
        glfwPollEvents();
        const SurfaceFrame frame = acquire_frame(spec, device.gpu, "load", warned);
        if (frame.quit) return false;
        if (!frame.texture) {
            drawn = 0;
            continue;
        }
        const Clock::time_point start = Clock::now();
        const Texture texture(frame.texture);
        const View view(wgpuTextureCreateView(texture.get(), nullptr));
        bool complete = false;
        submit(device.gpu, [&](WGPUCommandEncoder enc) {
            complete = scene.draw(enc, no_timer, i);
            render_pass(enc, view.get(), nullptr,
                        [&](WGPURenderPassEncoder pass) { blit.draw(pass, group); });
        });
        if (!complete) return false;
        const double work = ms_between(start, Clock::now());
        wgpuSurfacePresent(spec.surface);
        if (i >= SETTLE && drawn > 0) {
            pace.add_interval(ms_between(previous, start));
            pace.work.add(work);
        }
        ++drawn;
        previous = start;
    }
    return true;
}

int run_on(GLFWwindow* window, Device& device, const std::string& adapter, uint32_t w, uint32_t h) {
    device.gpu.instance = device.gpu.create_instance();
    if (!device.gpu.instance) return 1;
    const std::unique_ptr<WGPUSurfaceImpl, ReleaseSurface> surface(
        glfwGetWGPUSurface(device.gpu.instance, window));
    if (!surface || !open_device(device, adapter, surface.get())) return 1;
    std::printf("[load] adapter: %s\n", describe(device.info).c_str());

    int fb_w = 0, fb_h = 0;
    glfwGetFramebufferSize(window, &fb_w, &fb_h);
    SurfaceSpec spec{surface.get(), WGPUTextureFormat_Undefined, static_cast<uint32_t>(fb_w),
                     static_cast<uint32_t>(fb_h)};
    spec.format = configure_surface(spec.surface, device.gpu.adapter, device.gpu.device, spec.width,
                                    spec.height);
    std::printf("[load] window: scene with shapes %ux%u, surface %ux%u, keep it visible\n", w, h, spec.width,
                spec.height);

    Scene scene;
    Fullscreen blit;
    Pace pace;
    if (!scene.init(device.gpu, w, h, SceneContent::WithShapes) ||
        !blit.init(device.gpu, present_fs_wgsl(spec.format), 1, 0, spec.format)) {
        std::fprintf(stderr, "[load] the scene with shapes could not be started\n");
        return 1;
    }
    const WGPUTextureView source[] = {scene.output().view.get()};
    const Group group = blit.bind(source, nullptr);
    if (!group || !run_frames(window, device, spec, scene, blit, group.get(), pace)) {
        std::fprintf(stderr, "[load] the scene with shapes could not be drawn\n");
        return 1;
    }
    return print_pace(pace) && device.errors.load() == 0 ? 0 : 1;
}

} // namespace

int run_window(Device& device, const std::string& adapter, uint32_t w, uint32_t h) {
    const Glfw glfw;
    if (!glfw.ready) {
        std::fprintf(stderr, "[load] glfwInit failed\n");
        return 1;
    }
    glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);
    glfwWindowHint(GLFW_RESIZABLE, GLFW_FALSE);
    const std::unique_ptr<GLFWwindow, CloseWindow> window(glfwCreateWindow(
        static_cast<int>(w), static_cast<int>(h), "like-nes render load", nullptr, nullptr));
    if (!window) return 1;
    const int code = run_on(window.get(), device, adapter, w, h);
    device.gpu.shutdown();
    return code;
}

} // namespace renderload
