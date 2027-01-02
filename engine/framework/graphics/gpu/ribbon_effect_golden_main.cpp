#include <cstdio>

#include "platform_args.hpp"
#include "ribbon_effect_golden.hpp"
#include "shape_effect_golden.hpp"

namespace shape_effect_golden {

bool expect(bool ok, const char* what) { return ribbon_effect_golden::expect(ok, what); }

} // namespace shape_effect_golden

namespace ribbon_effect_golden {

bool expect(bool ok, const char* what) {
    if (!ok) std::printf("ribbon-effect-golden: FAIL: %s\n", what);
    return ok;
}

} // namespace ribbon_effect_golden

int main(int argc, char** argv) {
    using namespace ribbon_effect_golden;
    platform::Args utf8_argv(argc, argv);
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    GpuContext gpu;
    if (!expect(gpu.init(nullptr), "no GPU adapter")) return 1;
    int fails = check_builds(gpu);
    for (const render::RibbonBuild build : {render::RibbonBuild::Auto, render::RibbonBuild::Cpu}) {
        fails += check_sheet(gpu, build, false) + check_sheet(gpu, build, true);
        fails += check_path(gpu, build) + check_box(gpu, build) + check_rolled(gpu, build);
        fails += check_live(gpu, build) + check_once(gpu, build);
        fails += check_refusals(gpu, build) + check_untold(gpu, build) + check_reload(gpu, build) + check_load(gpu, build);
    }
    fails += check_limits(gpu);
    gpu.shutdown();
    if (fails != 0) return 1;
    std::printf("ribbon-effect-golden: PASS\n");
    return 0;
}
