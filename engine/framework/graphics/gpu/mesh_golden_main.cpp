#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

#include "golden_target.hpp"
#include "mesh_golden.hpp"
#include "mesh_golden_stage.hpp"
#include "platform_args.hpp"
#include "shape_import.hpp"

namespace mesh_golden {

bool expect(bool ok, const char* what) {
    if (!ok) std::printf("mesh-golden: FAIL: %s\n", what);
    return ok;
}

bool bake(const std::string& book, Baked& out) {
    std::vector<framework::graphics::ShapeSrc> shapes;
    std::vector<uint8_t> section;
    std::string error;
    if (!framework::graphics::import_shapes("sheet.shape", book, shapes, error) ||
        !framework::graphics::bake_shapes(shapes, section, error)) {
        std::printf("mesh-golden: %s\n", error.c_str());
        return false;
    }
    out.bytes.assign(section.size() / 8 + 1, 0);
    std::memcpy(out.bytes.data(), section.data(), section.size());
    return out.table.open(out.bytes.data(), section.size());
}

} // namespace mesh_golden

namespace {

using namespace mesh_golden;
using field_golden::H;
using field_golden::Reference;
using field_golden::Rule;
using field_golden::W;

constexpr int TOLERANCE = 4;

struct Difference {
    uint32_t pixels = 0;
    int worst = 0;
    std::size_t at = 0;
};

Difference compare(const std::vector<uint8_t>& px, const Reference& ref, const std::vector<uint8_t>& certain) {
    Difference out;
    if (px.size() != ref.px.size()) return {W * H, 255, 0};
    for (std::size_t i = 0; i < certain.size(); ++i) {
        if (certain[i] == 0) continue;
        int worst = 0;
        for (std::size_t c = i * 4; c < i * 4 + 4; ++c) worst = std::max(worst, std::abs(int{px[c]} - int{ref.px[c]}));
        if (worst > TOLERANCE) ++out.pixels;
        if (worst > out.worst) out = {out.pixels, worst, i};
    }
    return out;
}

std::vector<uint8_t> frame(GpuContext& gpu, const Sheet& sheet, const Baked& baked, WGPUTextureFormat format, bool& ok) {
    Stage s(64);
    if (!s.init(gpu, baked, format)) return {};
    uint32_t switches = 0;
    for (std::size_t i = 0; i < sheet.shapes.size(); ++i) {
        const field_golden::Shape& shape = sheet.shapes[i];
        if (i == 0 || sheet.names[i] != sheet.names[i - 1]) ++switches;
        ok = expect(s.meshes.push(s.draws, 0, baked.table.index_of(sheet.names[i].c_str()), shape.place,
                                  shape.style.fill, shape.style.soft),
                    "every mesh of the sheet is taken") && ok;
    }
    ok = expect(s.close(W, H) && s.built == 1, "every mesh and paint of the sheet share one run") && ok;
    uint32_t drawn = 0;
    std::vector<uint8_t> px = golden_target::render(
        gpu, [&](WGPURenderPassEncoder pass) { drawn = s.draw(pass); }, W, H, field_golden::CLEAR, format);
    ok = expect(drawn == switches, "one draw per change of the mesh") && ok;
    return px;
}

bool target(GpuContext& gpu, const Sheet& sheet, const Baked& baked, bool srgb) {
    const char* name = srgb ? "srgb" : "unorm";
    bool ok = true;
    const std::vector<uint8_t> px =
        frame(gpu, sheet, baked, srgb ? WGPUTextureFormat_RGBA8UnormSrgb : WGPUTextureFormat_RGBA8Unorm, ok);
    const std::vector<field_golden::Distances> distances = field_golden::measure(sheet.shapes);
    const std::vector<field_golden::Distances> mirrored = field_golden::measure(sheet.shapes, true);
    const Reference right = field_golden::reference(sheet.shapes, distances, Rule::Right, srgb);
    const Difference d = compare(px, right, right.certain);
    const auto unsure = std::count(right.certain.begin(), right.certain.end(), uint8_t{0});
    std::printf("mesh-golden: %s: %u mismatched, worst %d at %zu,%zu, %d left out\n", name, d.pixels, d.worst,
                d.at % W, d.at / W, static_cast<int>(unsure));
    ok = expect(d.pixels == 0, "GPU frame equals the CPU reference") && ok;
    ok = expect(unsure < 40, "the reference decides nearly every pixel") && ok;
    const struct {
        Rule rule;
        const char* name;
    } broken[] = {{Rule::EncodedGradient, "gradient in sRGB"}, {Rule::NoThinFade, "thin shape keeps opacity"},
                  {Rule::HardEdge, "hard edge"}, {Rule::MirroredTurn, "opposite turn"}};
    for (const auto& b : broken) {
        const Reference wrong =
            field_golden::reference(sheet.shapes, b.rule == Rule::MirroredTurn ? mirrored : distances, b.rule, srgb);
        const uint32_t n = compare(px, wrong, right.certain).pixels;
        std::printf("mesh-golden: %s: control: %s %u\n", name, b.name, n);
        ok = expect(n > 30, "a broken reference diverges") && ok;
    }
    return ok;
}

} // namespace

int main(int argc, char** argv) {
    platform::Args utf8_argv(argc, argv);
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    const Sheet drawn = sheet();
    Baked baked;
    if (!expect(bake(drawn.book, baked), "the sheet bakes")) return 1;
    GpuContext gpu;
    if (!expect(gpu.init(nullptr), "no GPU adapter")) return 1;
    int fails = target(gpu, drawn, baked, false) ? 0 : 1;
    fails += target(gpu, drawn, baked, true) ? 0 : 1;
    fails += check_order(gpu, baked) + check_neck(gpu, baked) + check_ink(gpu, baked) + check_again(gpu, baked);
    fails += check_missing(gpu, baked) + check_load(gpu, baked);
    gpu.shutdown();
    if (fails != 0) return 1;
    std::printf("mesh-golden: PASS\n");
    return 0;
}
