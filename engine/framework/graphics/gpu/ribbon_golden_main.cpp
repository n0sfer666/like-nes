#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <span>
#include <vector>

#include "draw_runs.hpp"
#include "golden_target.hpp"
#include "gpu.hpp"
#include "platform_args.hpp"
#include "ribbon_golden.hpp"

namespace {

using namespace ribbon_golden;

constexpr int TOLERANCE = 2;
constexpr uint32_t ROOM = COLUMNS * ROWS;

int fails = 0;

void check(bool ok, const char* what) {
    if (ok) return;
    std::printf("ribbon-golden: FAIL: %s\n", what);
    ++fails;
}

struct Difference {
    uint32_t pixels = 0;
    int worst = 0;
    std::size_t at = 0;
    uint32_t by_ribbon[ROOM] = {};
};

std::size_t ribbon_at(std::size_t pixel) { return pixel / W / CELL * COLUMNS + pixel % W / CELL; }

Difference compare(const std::vector<uint8_t>& px, const Reference& ref, const std::vector<uint8_t>& certain) {
    Difference out;
    if (px.size() != ref.px.size()) return {W * H, 255, 0, {}};
    for (std::size_t i = 0; i < certain.size(); ++i) {
        if (certain[i] == 0) continue;
        int worst = 0;
        for (std::size_t c = i * 4; c < i * 4 + 4; ++c) worst = std::max(worst, std::abs(int{px[c]} - int{ref.px[c]}));
        if (worst > TOLERANCE) {
            ++out.pixels;
            ++out.by_ribbon[ribbon_at(i)];
        }
        if (worst > out.worst) {
            out.worst = worst;
            out.at = i;
        }
    }
    return out;
}

std::vector<uint8_t> frame(GpuContext& gpu, const std::vector<Ribbon>& ribbons, WGPUTextureFormat format,
                           render::RibbonBuild build) {
    render::QuadRenderer quads;
    render::RibbonRenderer renderer;
    const std::vector<uint8_t> image = field_golden::texels();
    if (!quads.init(gpu.device, gpu.queue, format, 1) ||
        !quads.add_texture(image.data(), field_golden::TEX, field_golden::TEX) ||
        !renderer.init(gpu.device, gpu.queue, format, ROOM, 1024, build))
        return {};
    check(renderer.built_on_cpu() == (build == render::RibbonBuild::Cpu), "the ribbons are built where asked");
    std::vector<render::DrawItem> items(ROOM + 1);
    std::vector<uint64_t> keys(ROOM + 1);
    std::vector<render::RibbonPoint> points(1024);
    std::vector<render::RibbonShape> shapes(ROOM);
    render::DrawList draws(items, keys);
    render::RibbonList list(points, shapes);
    for (std::size_t i = 0; i < ribbons.size(); ++i) {
        render::RibbonStyle style = ribbons[i].style;
        style.profile = ribbons[i].stops;
        const int16_t layer = i < ribbons.size() / 2 ? 2 : 0;
        check(list.push(draws, layer, ribbons[i].path, ribbons[i].place, style), "every ribbon of the sheet is taken");
    }
    const render::Quad outside{.x = -8, .y = -8, .w = 1, .h = 1, .tw = 1, .th = 1};
    check(draws.push(render::DrawKind::Quads, 1, {0, 1, 0}) && quads.upload({&outside, 1}, W, H),
          "a sprite splits the ribbons");
    render::DrawRun runs[4];
    const uint32_t count = draws.build(runs);
    check(count == 3 && draws.dropped() == 0 && runs[2].range.first > 0, "the second ribbon run starts past zero");
    check(renderer.upload(list, draws, quads, W, H), "ribbons uploaded");
    uint32_t drawn = 0;
    const render::FieldRenderer fields;
    const render::MeshRenderer meshes;
    const render::FrameDraws all{quads, fields, meshes, std::span(runs).first(count), &renderer};
    std::vector<uint8_t> px = golden_target::render(
        gpu, [&](WGPURenderPassEncoder pass) { drawn = render::draw_runs(pass, all); }, W, H, field_golden::CLEAR,
        format);
    check(drawn == 3, "each run is one draw call");
    return px;
}

void target(GpuContext& gpu, const std::vector<Ribbon>& ribbons, bool srgb, render::RibbonBuild build) {
    const bool cpu = build == render::RibbonBuild::Cpu;
    const char* name = srgb ? (cpu ? "srgb on cpu" : "srgb") : (cpu ? "unorm on cpu" : "unorm");
    const std::vector<uint8_t> px =
        frame(gpu, ribbons, srgb ? WGPUTextureFormat_RGBA8UnormSrgb : WGPUTextureFormat_RGBA8Unorm, build);
    const Reference right = reference(ribbons, Rule::Right, srgb);
    const Difference d = compare(px, right, right.certain);
    const auto unsure = static_cast<uint32_t>(std::count(right.certain.begin(), right.certain.end(), uint8_t{0}));
    std::printf("ribbon-golden: %s: %u mismatched, worst %d at %zu,%zu, %u left out\n", name, d.pixels, d.worst,
                d.at % W, d.at / W, unsure);
    for (std::size_t i = 0; i < ribbons.size(); ++i)
        if (d.by_ribbon[i] != 0) std::printf("ribbon-golden: %s:   %u in %s\n", name, d.by_ribbon[i], ribbons[i].name);
    check(d.pixels == 0, "GPU frame equals the CPU reference");
    check(unsure < 100, "the reference decides nearly every pixel");
    const struct {
        Rule rule;
        const char* name;
    } broken[] = {{Rule::NoTrim, "no trim by the curvature radius"}, {Rule::NoMiterLimit, "no miter limit"},
                  {Rule::NoCaps, "every cap is butt"}, {Rule::EachPiece, "pieces drawn one over another"},
                  {Rule::OtherAnchor, "profile tied to the other length"}, {Rule::NoThinFade, "thin line keeps opacity"},
                  {Rule::EncodedGradient, "gradient in sRGB"}, {Rule::MirroredTurn, "opposite turn"},
                  {Rule::HardEdge, "hard edge"}, {Rule::UnscaledWidth, "width ignores scale"},
                  {Rule::OpenLoop, "a ring left open"}, {Rule::NoTint, "profile without its colour"},
                  {Rule::NoShortFade, "a short stub keeps opacity"},
                  {Rule::NoDash, "no dashes"}, {Rule::NoDashCaps, "dashes without caps"},
                  {Rule::DashFromVisible, "dashes counted from the visible part"},
                  {Rule::DashBackwards, "the opposite shift"}, {Rule::UnscaledDash, "dashes ignore scale"},
                  {Rule::UnfittedDash, "a torn dash on a ring"}, {Rule::DashPastEnd, "a dash from behind the end"},
                  {Rule::NoDashFade, "a short dash keeps opacity"},
                  {Rule::FlatTexture, "a texture laid over the ribbon"},
                  {Rule::UnfittedTexture, "a torn repeat on a ring"}, {Rule::UnscaledTexture, "a repeat ignores scale"},
                  {Rule::UnsqueezedTexture, "a texture cut by the profile"},
                  {Rule::MirroredTexture, "a texture upside down"},
                  {Rule::TextureFromVisible, "a texture counted from the visible part"},
                  {Rule::TextureCutAtCap, "a cap without the texture"}};
    for (const auto& b : broken) {
        const uint32_t n = compare(px, reference(ribbons, b.rule, srgb), right.certain).pixels;
        std::printf("ribbon-golden: %s: control: %s %u\n", name, b.name, n);
        check(n > 10, "a broken reference diverges");
    }
}

} // namespace

int main(int argc, char** argv) {
    platform::Args utf8_argv(argc, argv);
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    GpuContext gpu;
    if (!gpu.init(nullptr)) {
        std::printf("ribbon-golden: FAIL: no GPU adapter\n");
        return 1;
    }
    const std::vector<Ribbon> ribbons = sheet();
    check(ribbons.size() == ROOM, "the sheet is full");
    if (ribbons.size() == ROOM) {
        for (const render::RibbonBuild build : {render::RibbonBuild::Auto, render::RibbonBuild::Cpu}) {
            target(gpu, ribbons, false, build);
            target(gpu, ribbons, true, build);
            fails += check_load(gpu, build);
            fails += check_cull(gpu, build);
            fails += check_depth(gpu, build);
            fails += check_once(gpu, build);
            fails += check_baked(gpu, build);
        }
    }
    fails += check_limits(gpu);
    gpu.shutdown();
    if (fails != 0) return 1;
    std::printf("ribbon-golden: PASS\n");
    return 0;
}
