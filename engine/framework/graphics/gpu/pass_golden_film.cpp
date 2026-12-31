#include "pass_golden_film.hpp"

namespace pass_golden {
namespace {

constexpr float HALF = SIDE / 2.0f;
constexpr uint32_t RED = 0xff0000ffu, GREEN = 0x00ff00ffu;

} // namespace

Film::Film(const GpuContext& gpu, const mesh_golden::Baked& baked)
    : scene(middle_golden::open(gpu, baked, format)), canvas(gpu, format), invert(gpu, format.color) {
    copy.init(gpu.device);
    const auto draw = [this](const render::PassContext& context) { invert.draw(context); };
    passes = {{"wave", true, true, draw}, {"glow", true, true, draw}};
    ready = scene != nullptr && fill();
}

bool Film::fill() {
    render::DrawList& draws = scene->stage.draws;
    scene->stage.clear();
    const bool pushed = box(*scene, 0, HALF, HALF, HALF, HALF, RED) && render::push_pass(draws, 1, 0) &&
                        render::push_pass(draws, 1, 1) && box(*scene, 2, HALF, HALF, HALF / 2, HALF, GREEN);
    return pushed && scene->stage.close(SIDE, SIDE) && scene->stage.built == 3;
}

void Film::record(WGPUCommandEncoder encoder, render::PassTimer* timer) {
    render::draw_frame(encoder, canvas.target(), draws_of(*scene), passes, copy, timer);
}

void Film::draw_part(WGPUCommandEncoder encoder, WGPULoadOp load, uint32_t run) const {
    const render::FrameTarget target = canvas.target();
    const render::FrameDraws draws = draws_of(*scene);
    WGPURenderPassColorAttachment color = {};
    color.view = target.color;
    color.loadOp = load;
    color.storeOp = WGPUStoreOp_Store;
    color.clearValue = target.clear;
    WGPURenderPassDescriptor desc = {};
    desc.colorAttachmentCount = 1;
    desc.colorAttachments = &color;
    WGPURenderPassEncoder pass = wgpuCommandEncoderBeginRenderPass(encoder, &desc);
    render::draw_runs(pass, draws.quads, draws.fields, draws.meshes, draws.runs.subspan(run, 1));
    wgpuRenderPassEncoderEnd(pass);
    wgpuRenderPassEncoderRelease(pass);
}

void Film::record_by_hand(WGPUCommandEncoder encoder) {
    const render::FrameTarget target = canvas.target();
    draw_part(encoder, WGPULoadOp_Clear, 0);
    for (uint32_t i = 0; i < passes.size(); ++i) {
        render::PassContext context;
        context.encoder = encoder;
        context.frame = copy.take(encoder, target.texture);
        context.target = target.color;
        invert.draw(context);
    }
    draw_part(encoder, WGPULoadOp_Load, 2);
}

void Film::shoot(render::PassTimer* timer) {
    if (timer) timer->begin_frame();
    canvas.submit([&](WGPUCommandEncoder encoder) { record(encoder, timer); });
    if (timer) timer->end_frame();
}

} // namespace pass_golden
