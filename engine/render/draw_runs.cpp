#include "draw_runs.hpp"

#include <algorithm>
#include <ranges>

namespace render {
namespace {

bool of_meshes(const DrawRun& run) { return run.kind == DrawKind::Meshes; }

class Depths {
public:
    Depths(WGPURenderPassEncoder pass, const MeshRenderer& meshes, const DrawArea& area)
        : pass_(pass), meshes_(meshes), area_(area), on_(meshes.middles() != 0),
          placed_(area.width > 0 && area.height > 0) {
        if (!placed_) area_ = {0, 0, meshes.width(), meshes.height()};
    }

    uint32_t open(std::span<const DrawRun> runs) {
        if (on_ || placed_) flat(0, 1);
        if (!on_) return 0;
        const auto first = std::ranges::find_if(runs, of_meshes);
        below_ = first == runs.end() ? meshes_.uploaded() : first->range.first;
        uint32_t draws = 0, from = 0, to = 0;
        for (const DrawRun& run : runs | std::views::reverse | std::views::filter(of_meshes)) {
            if (run.range.first + run.range.count != from) {
                draws += meshes_.draw_middles(pass_, from, to);
                to = run.range.first + run.range.count;
            }
            from = run.range.first;
        }
        return draws + meshes_.draw_middles(pass_, from, to);
    }
    void enter(const DrawRun& run) {
        if (!on_) return;
        if (of_meshes(run)) {
            below_ = run.range.first + run.range.count;
            flat(0, 1);
        } else {
            flat(meshes_.depth_at(below_), meshes_.depth_at(below_));
        }
    }
    void close() {
        if (on_) flat(0, 1);
    }

private:
    void flat(float nearest, float farthest) {
        wgpuRenderPassEncoderSetViewport(pass_, area_.x, area_.y, area_.width, area_.height, nearest, farthest);
    }

    WGPURenderPassEncoder pass_;
    const MeshRenderer& meshes_;
    DrawArea area_;
    uint32_t below_ = 0;
    bool on_;
    bool placed_;
};

} // namespace

uint32_t draw_runs(WGPURenderPassEncoder pass, const FrameDraws& draws, const DrawArea& area, RunsSkipped* skipped) {
    RunsSkipped lost;
    Depths depths(pass, draws.meshes, area);
    uint32_t count = depths.open(draws.runs);
    for (const DrawRun& run : draws.runs) {
        if (run.kind == DrawKind::Passes) {
            lost.passes += run.range.count;
            continue;
        }
        if (run.kind == DrawKind::Ribbons && draws.ribbons == nullptr) {
            lost.ribbons += run.range.count;
            continue;
        }
        depths.enter(run);
        switch (run.kind) {
            case DrawKind::Quads: count += draws.quads.draw(pass, std::span(&run.range, 1)); break;
            case DrawKind::Fields: count += draws.fields.draw(pass, draws.quads, run.range); break;
            case DrawKind::Meshes: count += draws.meshes.draw(pass, draws.quads, run.range); break;
            case DrawKind::Ribbons: count += draws.ribbons->draw(pass, draws.quads, run.range); break;
            case DrawKind::Passes: break;
        }
    }
    depths.close();
    if (skipped) *skipped = lost;
    return count;
}

uint32_t draw_runs(WGPURenderPassEncoder pass, const QuadRenderer& quads, const FieldRenderer& fields,
                   const MeshRenderer& meshes, std::span<const DrawRun> runs, const DrawArea& area,
                   uint32_t* skipped_passes) {
    RunsSkipped skipped;
    const uint32_t count = draw_runs(pass, {quads, fields, meshes, runs}, area, &skipped);
    if (skipped_passes) *skipped_passes = skipped.passes;
    return count;
}

} // namespace render
