#include <cstdio>

#include "frame_check.hpp"
#include "lines.hpp"
#include "live.hpp"
#include "platform_args.hpp"
#include "ribbons.hpp"
#include "scene.hpp"
#include "target.hpp"
#include "wave.hpp"

namespace {

constexpr uint32_t FRAMES = 8;
constexpr uint32_t MAX_PASSES = 8;

bool draw(const GpuContext& gpu) {
    // docs:begin(format)
    const render::PassFormat format(WGPUTextureFormat_RGBA8Unorm, WGPUTextureFormat_Depth24Plus);
    // docs:end(format)
    Screen screen;
    Lists lists;
    Ribbons ribbons;
    Lines lines;
    Live live;
    if (!screen.start(gpu, format) || !screen.load() || !ribbons.start(gpu, format) || !lines.load(screen.quads))
        return false;
    const Target target(gpu, format, WIDTH, HEIGHT);

    // docs:begin(passes)
    const Wave wave(gpu, format.color);
    const render::GamePass passes[] = {
        {.name = "wave", .reads_frame = true, .writes_frame = true,
         .draw = [&wave](const render::PassContext& context) { wave.draw(context); }}};
    render::FrameCopy copy;
    copy.init(gpu.device);
    // docs:end(passes)
    // docs:begin(timer)
    render::PassTimer timer;
    if (!timer.init(gpu.device, gpu.queue, MAX_PASSES)) std::printf("sdk-shapes: this GPU gives no pass times\n");
    // docs:end(timer)

    render::FrameCount count;
    for (uint32_t frame = 0; frame < FRAMES; ++frame) {
        if (!fill(lists, screen, 0) || !ribbons.fill(lists.draws) || !lines.fill(ribbons.list, lists.draws) ||
            !live.fill(ribbons.list, lists.draws, frame))
            return false;
        const std::span<const render::DrawRun> runs = close(lists, screen);
        if (runs.empty() || !ribbons.upload(lists.draws, screen.quads)) return false;
        // docs:begin(frame)
        timer.begin_frame();
        target.submit([&](WGPUCommandEncoder encoder) {
            const render::FrameDraws draws = {screen.quads, screen.fields, screen.meshes, runs, &ribbons.renderer};
            count = render::draw_frame(encoder, target.frame(), draws, passes, copy, &timer);
        });
        timer.end_frame();
        // docs:end(frame)
        if (count.passes != 1 || count.skipped != 0 || count.ribbons_skipped != 0) return false;
    }
    const bool ok = picture_matches(target.read());
    timer.begin_frame();
    // docs:begin(times)
    for (const render::PassTime& time : timer.times()) std::printf("sdk-shapes: GPU: %s %.3f ms\n", time.name, time.ms);
    // docs:end(times)
    return ok;
}

} // namespace

int main(int argc, char** argv) {
    platform::Args args(argc, argv);
    // docs:begin(gpu)
    GpuContext gpu;
    gpu.timestamps = true;
    if (!gpu.init(nullptr)) {
        std::printf("sdk-shapes: FAIL: no GPU adapter\n");
        return 1;
    }
    // docs:end(gpu)
    const bool ok = draw(gpu);
    gpu.shutdown();
    std::printf("sdk-shapes: %s\n", ok ? "PASS" : "FAIL");
    return ok ? 0 : 1;
}
