#include "window.hpp"

#include "pilot_session.hpp"

#include <GLFW/glfw3.h>
#include <glfw3webgpu.h>

#include <algorithm>
#include <chrono>
#include <cstdio>

#include "desktop_input.hpp"
#include "renderer.hpp"
#include "sim_tick.hpp"

namespace pilot {
namespace {
using Clock = std::chrono::steady_clock;
}

int run_window(Session& game, uint64_t frame_limit) {
    if (!glfwInit()) {
        std::fprintf(stderr, "[pilot] glfwInit failed\n");
        return 1;
    }
    glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);
    glfwWindowHint(GLFW_RESIZABLE, GLFW_TRUE);
    GLFWwindow* window = glfwCreateWindow(1280, 720, "Pilot - like-nes", nullptr, nullptr);
    if (!window) {
        std::fprintf(stderr, "[pilot] could not create GLFW window\n");
        glfwTerminate();
        return 1;
    }

    GpuContext gpu;
    WGPUSurface surface = nullptr;
    DesktopRenderer renderer;
    const int result = [&]() {
        gpu.instance = gpu.create_instance();
        if (!gpu.instance) {
            std::fprintf(stderr, "[pilot] could not create WebGPU instance\n");
            return 1;
        }
        surface = glfwGetWGPUSurface(gpu.instance, window);
        if (!surface) {
            std::fprintf(stderr, "[pilot] could not create WebGPU surface\n");
            return 1;
        }
        if (!gpu.init(surface)) {
            std::fprintf(stderr, "[pilot] WebGPU initialization failed\n");
            return 1;
        }

        int width = 0, height = 0;
        glfwGetFramebufferSize(window, &width, &height);
        while ((width <= 0 || height <= 0) && !glfwWindowShouldClose(window)) {
            glfwWaitEventsTimeout(0.05);
            glfwGetFramebufferSize(window, &width, &height);
        }
        if (glfwWindowShouldClose(window)) return 0;
        if (!renderer.init(surface, gpu, static_cast<uint32_t>(width), static_cast<uint32_t>(height)))
            return 1;

        DesktopInput input;
        if (!input.init(window, game.deadzone())) return 1;
        bool boxes = false;
        uint64_t ticks = 0;
        int64_t accumulator = 0;
        auto previous = Clock::now();
        int run_result = 0;
        while (!glfwWindowShouldClose(window) && (!frame_limit || ticks < frame_limit)) {
            glfwPollEvents();
            input.poll_devices();
            if (gpu.device_lost.load()) {
                std::fprintf(stderr, "[pilot] GPU device was lost\n");
                run_result = 1;
                break;
            }
            const auto now = Clock::now();
            const auto elapsed = std::chrono::duration_cast<std::chrono::nanoseconds>(now - previous);
            previous = now;
            constexpr auto frame_gap = std::chrono::milliseconds(250);
            accumulator += std::min(elapsed, std::chrono::duration_cast<std::chrono::nanoseconds>(frame_gap)).count()
                           * sim::TICK_HZ;
            while (accumulator >= 1'000'000'000 && (!frame_limit || ticks < frame_limit)) {
                game.begin_tick();
                game.advance(input.sample(static_cast<uint32_t>(ticks), boxes, game.deadzone()));
                ++ticks;
                accumulator -= 1'000'000'000;
            }
            if (frame_limit && ticks >= frame_limit) break;
            if (!renderer.draw(window, gpu, game, boxes)) {
                run_result = 1;
                break;
            }
            if (accumulator < 1'000'000'000) glfwWaitEventsTimeout(0.001);
        }
        return run_result;
    }();

    renderer.shutdown();
    if (surface) wgpuSurfaceRelease(surface);
    gpu.shutdown();
    glfwDestroyWindow(window);
    glfwTerminate();
    return result;
}

} // namespace pilot
