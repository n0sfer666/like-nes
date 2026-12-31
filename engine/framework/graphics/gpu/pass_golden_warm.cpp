#include <algorithm>
#include <cstdio>
#include <limits>

#include "framework_alloc_probe.hpp"
#include "framework_alloc_probe_control.hpp"
#include "golden_target.hpp"
#include "pass_golden_film.hpp"

namespace pass_golden {
namespace {

constexpr uint32_t WARM = 16, FRAMES = 64;

template <class Work>
long allocations(const Work& work) {
    framework::probe::allocs = 0;
    framework::probe::in_hot = true;
    work();
    framework::probe::in_hot = false;
    return framework::probe::allocs;
}

} // namespace

int check_warm(GpuContext& gpu, const mesh_golden::Baked& baked) {
    Film film(gpu, baked);
    if (!expect(film.ready, "the film is ready")) return 1;
    bool ok = expect(allocations([] { framework::probe::control::plain_allocation(); }) > 0,
                     "the allocation counter sees an allocation");
    long engine = std::numeric_limits<long>::max(), by_hand = engine;
    Frame drawn, wanted;
    for (uint32_t frame = 0; frame < WARM + FRAMES; ++frame) {
        long ours = 0, theirs = 0;
        film.canvas.submit([&](WGPUCommandEncoder encoder) {
            ours = allocations([&] { film.record(encoder, nullptr); });
        });
        if (frame == 0) drawn = film.canvas.read();
        film.canvas.submit([&](WGPUCommandEncoder encoder) {
            theirs = allocations([&] { film.record_by_hand(encoder); });
        });
        if (frame == 0) wanted = film.canvas.read();
        if (frame < WARM) continue;
        engine = std::min(engine, ours);
        by_hand = std::min(by_hand, theirs);
    }
    std::printf("pass-golden: warm: %ld allocations a frame, %ld by hand\n", engine, by_hand);
    ok = expect(golden_target::mismatched(wanted, drawn) == 0, "the frame by hand is the same frame") && ok;
    ok = expect(engine <= by_hand, "a warm frame with passes allocates no more than the driver does") && ok;
    return ok ? 0 : 1;
}

} // namespace pass_golden
