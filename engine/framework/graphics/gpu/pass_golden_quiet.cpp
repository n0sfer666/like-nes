#include <algorithm>
#include <chrono>
#include <span>
#include <string_view>
#include <thread>

#include "pass_golden_film.hpp"
#include "tick_slot.hpp"

namespace pass_golden {
namespace {

constexpr uint32_t TRIES = 2000, ROOM = 8;

void clear_only(const render::PassContext& context) {
    WGPURenderPassColorAttachment color = {};
    color.view = context.target;
    color.loadOp = WGPULoadOp_Clear;
    color.storeOp = WGPUStoreOp_Store;
    WGPURenderPassDescriptor desc = {};
    desc.colorAttachmentCount = 1;
    desc.colorAttachments = &color;
    WGPURenderPassEncoder pass = context.begin(desc);
    wgpuRenderPassEncoderEnd(pass);
    wgpuRenderPassEncoderRelease(pass);
}

bool timed(const render::PassTimer& timer, const char* name) {
    return std::ranges::any_of(timer.times(), [name](const render::PassTime& time) { return std::string_view(time.name) == name; });
}

bool wait_for(render::PassTimer& timer, Film& film, std::span<const render::DrawRun> runs, bool wanted) {
    for (uint32_t frame = 0; frame < TRIES; ++frame) {
        timer.begin_frame();
        film.canvas.submit([&](WGPUCommandEncoder encoder) {
            render::FrameDraws draws = draws_of(*film.scene);
            render::draw_frame(encoder, film.canvas.target(), {draws.quads, draws.fields, draws.meshes, runs},
                               film.passes, film.copy, &timer);
        });
        timer.end_frame();
        if (timed(timer, "glow") == wanted) return true;
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    return false;
}

bool own_stamps(const GpuContext& gpu, const Film& film) {
    render::TickSlot slot;
    if (!slot.init(gpu.device, gpu.queue, 1)) return false;
    slot.open();
    film.canvas.submit([&](WGPUCommandEncoder encoder) {
        WGPURenderPassColorAttachment color = {};
        color.view = film.canvas.target().color;
        color.loadOp = WGPULoadOp_Clear;
        color.storeOp = WGPUStoreOp_Store;
        WGPURenderPassDescriptor desc = {};
        desc.colorAttachmentCount = 1;
        desc.colorAttachments = &color;
        desc.timestampWrites = slot.stamp();
        WGPURenderPassEncoder pass = render::begin_timed_pass(encoder, desc, nullptr, "own");
        wgpuRenderPassEncoderEnd(pass);
        wgpuRenderPassEncoderRelease(pass);
    });
    return slot.wait() && std::ranges::max(slot.ticks()) > 0;
}

} // namespace

int check_quiet(GpuContext& gpu, const mesh_golden::Baked& baked) {
    Film film(gpu, baked);
    render::PassTimer timer;
    if (!expect(film.ready && started(timer, gpu, ROOM), "a timer for quiet passes")) return 1;
    film.passes.push_back(film.passes[0]);
    film.passes[0] = {"quiet", false, true, clear_only};
    film.passes[2].name = nullptr;
    const render::DrawRun runs[] = {{.range = {.first = 1, .count = 1}, .kind = render::DrawKind::Passes},
                                    {.range = {.first = 0, .count = 1}, .kind = render::DrawKind::Passes},
                                    {.range = {.first = 2, .count = 1}, .kind = render::DrawKind::Passes}};
    bool ok = expect(wait_for(timer, film, runs, true), "a pass that only clears leaves the others their times");
    ok = expect(timer.frame_ms() > 0 && timer.unmeasured() == 0, "a frame with quiet passes has a time") && ok;
    ok = expect(timed(timer, ""), "a pass without a name is measured") && ok;
    ok = expect(wait_for(timer, film, {}, false), "the times of a frame long gone are dropped") && ok;
    ok = expect(own_stamps(gpu, film), "the stamps of the game stay without a timer") && ok;
    return ok ? 0 : 1;
}

} // namespace pass_golden
