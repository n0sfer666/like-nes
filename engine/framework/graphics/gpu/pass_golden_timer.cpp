#include <chrono>
#include <cstdio>
#include <string>
#include <thread>

#include "pass_golden_film.hpp"

namespace pass_golden {
namespace {

constexpr uint32_t WARM = 16, WAIT_FRAMES = 2000, ROOM = 16;

bool wait_times(Film& film, render::PassTimer& timer) {
    for (uint32_t frame = 0; frame < WAIT_FRAMES && timer.times().empty(); ++frame) {
        film.shoot(&timer);
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    return !timer.times().empty();
}

} // namespace

bool started(render::PassTimer& timer, const GpuContext& gpu, uint32_t room) {
    for (const uint32_t pause : {50u, 150u, 300u})
        if (timer.init(gpu.device, gpu.queue, room, pause)) return true;
    return false;
}

std::string names(const render::PassTimer& timer) {
    std::string all;
    for (const render::PassTime& time : timer.times()) all += std::string(all.empty() ? "" : " ") + time.name;
    return all;
}

int check_timer(const mesh_golden::Baked& baked) {
    bool ok = true;
    for (const bool asked : {false, true}) {
        GpuContext gpu;
        gpu.timestamps = asked;
        if (!expect(gpu.init(nullptr), "a device for the timer")) return 1;
        {
            Film film(gpu, baked);
            if (!expect(film.ready, "the film is ready")) return 1;
            const bool can = wgpuDeviceHasFeature(gpu.device, WGPUFeatureName_TimestampQuery);
            render::PassTimer timer;
            const bool on = can ? started(timer, gpu, ROOM) : timer.init(gpu.device, gpu.queue, ROOM);
            ok = expect(on == can && (asked || !can), "the timer needs the flag and the feature") && ok;
            film.shoot(nullptr);
            const Frame want = film.canvas.read();
            film.shoot(&timer);
            ok = expect(!want.empty() && film.canvas.read() == want, "a timer does not change the frame") && ok;
            if (can) {
                ok = expect(wait_times(film, timer), "the times arrive without waiting") && ok;
                ok = expect(names(timer) == "draw wave glow draw", "the times go by name in the order of drawing") && ok;
                double sum = 0;
                bool sane = true;
                for (const render::PassTime& time : timer.times()) {
                    sum += time.ms;
                    sane = sane && time.ms >= 0;
                }
                ok = expect(sane && sum > 0 && sum <= timer.frame_ms() * 1.001, "the passes add up to the frame") && ok;
                std::printf("pass-golden: timer: %s: %.3f ms of %.3f\n", names(timer).c_str(), sum, timer.frame_ms());
                const render::PassTime* const place = timer.times().data();
                for (uint32_t frame = 0; frame < WARM; ++frame) film.shoot(&timer);
                ok = expect(timer.times().data() == place, "a warm timer keeps its memory") && ok;
                render::PassTimer small;
                ok = expect(started(small, gpu, 2), "a small timer starts") && ok;
                film.shoot(&small);
                ok = expect(small.unmeasured() == 2, "passes without a place are counted") && ok;
                ok = expect(wait_times(film, small) && names(small) == "draw wave", "the measured ones are kept") && ok;
                ok = check_quiet(gpu, baked) == 0 && ok;
            } else {
                ok = expect(timer.times().empty() && timer.unmeasured() == 0, "a timer that is off reports nothing") && ok;
                std::printf("pass-golden: timer: off, %s\n", asked ? "this adapter has no timestamps" : "not asked for");
            }
        }
        gpu.shutdown();
    }
    return ok ? 0 : 1;
}

} // namespace pass_golden
