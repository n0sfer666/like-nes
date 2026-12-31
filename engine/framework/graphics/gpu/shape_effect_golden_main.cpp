#include <cstdio>

#include "field_golden.hpp"
#include "golden_target.hpp"
#include "platform_args.hpp"
#include "shape_effect_golden.hpp"

namespace shape_effect_golden {

bool expect(bool ok, const char* what) {
    if (!ok) std::printf("shape-effect-golden: FAIL: %s\n", what);
    return ok;
}

std::vector<uint8_t> picture(GpuContext& gpu, const mesh_golden::Stage& stage, uint32_t w, uint32_t h,
                             WGPUTextureFormat format) {
    return golden_target::render(
        gpu, [&](WGPURenderPassEncoder pass) { stage.draw(pass); }, w, h, field_golden::CLEAR, format);
}

} // namespace shape_effect_golden

int main(int argc, char** argv) {
    using namespace shape_effect_golden;
    platform::Args utf8_argv(argc, argv);
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    const mesh_golden::Sheet sheet = mesh_golden::sheet();
    mesh_golden::Baked baked;
    if (!expect(mesh_golden::bake(sheet.book, baked), "the sheet bakes")) return 1;
    GpuContext gpu;
    if (!expect(gpu.init(nullptr), "no GPU adapter")) return 1;
    int fails = check_sheet(gpu, baked, sheet, false) + check_sheet(gpu, baked, sheet, true);
    fails += check_slide(gpu, baked) + check_box(gpu, baked) + check_unmarked(gpu, baked);
    fails += check_aux(gpu, baked) + check_colour(gpu, baked) + check_edges(gpu, baked);
    fails += check_fallback(gpu, baked) + check_reload(gpu, baked) + check_warm(gpu, baked);
    fails += check_recipes(gpu, baked);
    gpu.shutdown();
    if (fails != 0) return 1;
    std::printf("shape-effect-golden: PASS\n");
    return 0;
}
