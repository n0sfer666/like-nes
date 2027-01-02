#include <cstdio>
#include <string_view>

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
    const std::string_view part = argc > 1 ? argv[1] : "";
    const bool on_gpu = part != "cpu", on_cpu = part != "gpu";
    if (!expect(argc <= 2 && (part.empty() || !on_gpu || !on_cpu), "the only argument is gpu or cpu")) return 1;
    GpuContext gpu;
    if (!expect(gpu.init(nullptr), "no GPU adapter")) return 1;
    int fails = on_gpu ? check_builds(gpu) : 0;
    for (const render::RibbonBuild build : {render::RibbonBuild::Auto, render::RibbonBuild::Cpu}) {
        if (!(build == render::RibbonBuild::Cpu ? on_cpu : on_gpu)) continue;
        fails += check_sheet(gpu, build, false) + check_sheet(gpu, build, true);
        fails += check_path(gpu, build) + check_box(gpu, build) + check_rolled(gpu, build);
        fails += check_live(gpu, build) + check_once(gpu, build);
        fails += check_refusals(gpu, build) + check_untold(gpu, build) + check_reload(gpu, build) + check_load(gpu, build);
    }
    if (on_gpu) fails += check_limits(gpu);
    gpu.shutdown();
    if (fails != 0) return 1;
    std::printf("ribbon-effect-golden: PASS\n");
    return 0;
}
