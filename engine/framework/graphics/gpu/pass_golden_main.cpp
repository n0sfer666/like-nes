#include <algorithm>
#include <cstdio>

#include "golden_target.hpp"
#include "pass_golden.hpp"
#include "platform_args.hpp"

namespace pass_golden {

bool expect(bool ok, const char* what) {
    if (!ok) std::printf("pass-golden: FAIL: %s\n", what);
    return ok;
}

namespace {

constexpr uint32_t SEEDS = 8;

Frame shoot_plain(const Canvas& canvas, const Scene& scene) {
    canvas.submit([&](WGPUCommandEncoder encoder) {
        const render::FrameTarget target = canvas.target();
        WGPURenderPassColorAttachment color = {};
        color.view = target.color;
        color.loadOp = WGPULoadOp_Clear;
        color.storeOp = WGPUStoreOp_Store;
        color.clearValue = target.clear;
        WGPURenderPassDepthStencilAttachment depth = {};
        depth.view = target.depth;
        depth.depthLoadOp = WGPULoadOp_Clear;
        depth.depthStoreOp = WGPUStoreOp_Discard;
        depth.depthClearValue = 1;
        depth.stencilLoadOp = WGPULoadOp_Clear;
        depth.stencilStoreOp = WGPUStoreOp_Discard;
        WGPURenderPassDescriptor desc = {};
        desc.colorAttachmentCount = 1;
        desc.colorAttachments = &color;
        desc.depthStencilAttachment = target.depth ? &depth : nullptr;
        WGPURenderPassEncoder pass = wgpuCommandEncoderBeginRenderPass(encoder, &desc);
        scene.stage.draw(pass);
        wgpuRenderPassEncoderEnd(pass);
        wgpuRenderPassEncoderRelease(pass);
    });
    return canvas.read();
}

void open_and_close(const render::PassContext& context) {
    WGPURenderPassEncoder pass = context.begin();
    wgpuRenderPassEncoderEnd(pass);
    wgpuRenderPassEncoderRelease(pass);
}

int check_empty(GpuContext& gpu, const mesh_golden::Baked& baked, const render::PassFormat& format, const char* name) {
    const std::unique_ptr<Scene> scene = middle_golden::open(gpu, baked, format);
    if (!expect(scene != nullptr, "the stage is ready")) return 1;
    const Canvas canvas(gpu, format);
    render::FrameCopy copy;
    copy.init(gpu.device);
    const std::vector<render::GamePass> passes = {
        {.name = "nothing", .draw = [](const render::PassContext&) {}},
        {.name = "opened", .writes_frame = true, .draw = open_and_close},
        {.name = "copied", .reads_frame = true, .writes_frame = true, .draw = open_and_close}};
    constexpr int16_t LAYERS[] = {-1, 0, 1, 2, 3, 5};
    uint32_t alone = 0, split = 0, middles = 0;
    bool ok = true;
    for (uint32_t seed = 1; seed <= SEEDS; ++seed) {
        ok = expect(middle_golden::fill(*scene, baked, seed), "a scene is uploaded") && ok;
        const Frame want = shoot_plain(canvas, *scene);
        const Shot whole = shoot(canvas, *scene, {}, copy);
        alone += golden_target::mismatched(want, whole.pixels);
        for (uint32_t i = 0; i < std::size(LAYERS); ++i)
            ok = expect(render::push_pass(scene->stage.draws, LAYERS[i], i % 3), "a pass takes a place") && ok;
        ok = expect(scene->stage.close(SIDE, SIDE), "a list with passes is uploaded") && ok;
        const Shot cut = shoot(canvas, *scene, passes, copy);
        split += golden_target::mismatched(want, cut.pixels);
        middles += scene->stage.renderer.middles();
        ok = expect(cut.count.passes == std::size(LAYERS) && cut.count.skipped == 0, "every pass is called once") && ok;
        ok = expect(whole.count.passes == 0 && whole.count.draws > 0 && cut.count.draws >= whole.count.draws,
                    "the draws are counted through the cuts") && ok;
    }
    std::printf("pass-golden: %s: %u mismatched; around empty passes: %u; middles: %u\n", name, alone, split, middles);
    ok = expect(alone == 0, "a frame without passes equals the runs in one pass") && ok;
    ok = expect(split == 0, "empty passes leave the frame as it was") && ok;
    ok = expect((middles > 0) == format.deep(), "the middles are drawn with a depth alone") && ok;
    return ok ? 0 : 1;
}

} // namespace
} // namespace pass_golden

int main(int argc, char** argv) {
    using namespace pass_golden;
    platform::Args utf8_argv(argc, argv);
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    mesh_golden::Baked baked;
    if (!expect(mesh_golden::bake(mesh_golden::sheet().book, baked), "the sheet bakes")) return 1;
    GpuContext gpu;
    if (!expect(gpu.init(nullptr), "no GPU adapter")) return 1;
    constexpr WGPUTextureFormat UNORM = WGPUTextureFormat_RGBA8Unorm, SRGB = WGPUTextureFormat_RGBA8UnormSrgb;
    constexpr WGPUTextureFormat DEPTH = WGPUTextureFormat_Depth24Plus;
    int fails = check_empty(gpu, baked, UNORM, "unorm") + check_empty(gpu, baked, SRGB, "srgb");
    fails += check_empty(gpu, baked, {UNORM, DEPTH}, "unorm with depth");
    fails += check_empty(gpu, baked, {SRGB, DEPTH}, "srgb with depth");
    fails += check_empty(gpu, baked, {UNORM, WGPUTextureFormat_Depth24PlusStencil8}, "unorm with stencil");
    fails += check_layers(gpu, baked) + check_context(gpu, baked) + check_skips(gpu, baked) +
             check_warm(gpu, baked) + check_stencil(gpu);
    gpu.shutdown();
    fails += check_timer(baked);
    if (fails != 0) return 1;
    std::printf("pass-golden: PASS\n");
    return 0;
}
