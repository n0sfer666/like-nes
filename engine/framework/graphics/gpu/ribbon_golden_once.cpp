#include "ribbon_golden_once.hpp"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <iterator>
#include <random>

#include "draw_runs.hpp"
#include "field_make.hpp"
#include "golden_target.hpp"

namespace ribbon_golden {
namespace {

constexpr uint32_t CROWD = 768, POINTS = 2048, TOLERANCE = 2;
constexpr WGPUTextureFormat UNORM = WGPUTextureFormat_RGBA8Unorm, SRGB = WGPUTextureFormat_RGBA8UnormSrgb,
                            STENCIL = WGPUTextureFormat_Depth24PlusStencil8;

int fails = 0;

void check(bool ok, const char* what) {
    if (ok) return;
    std::printf("ribbon-golden: FAIL: once: %s\n", what);
    ++fails;
}

using Pixels = std::vector<uint8_t>;

struct Kit {
    explicit Kit(const render::PassFormat& target)
        : format(target), items(CROWD), keys(CROWD), runs(CROWD), points(POINTS), shapes(CROWD) {}

    render::PassFormat format;
    render::QuadRenderer quads;
    render::RibbonRenderer ribbons;
    std::vector<render::DrawItem> items;
    std::vector<uint64_t> keys;
    std::vector<render::DrawRun> runs;
    std::vector<render::RibbonPoint> points;
    std::vector<render::RibbonShape> shapes;
    uint32_t drawn = 0;

    bool init(const GpuContext& gpu, render::RibbonBuild build) {
        const Pixels image = field_golden::texels();
        return quads.init(gpu.device, gpu.queue, format, 1) &&
               quads.add_texture(image.data(), field_golden::TEX, field_golden::TEX) &&
               ribbons.init(gpu.device, gpu.queue, format, CROWD, POINTS, build);
    }
    Pixels shoot(GpuContext& gpu, const std::vector<Ribbon>& scene, uint32_t times = 1) {
        render::DrawList draws(items, keys);
        render::RibbonList list(points, shapes);
        for (const Ribbon& r : scene) {
            render::RibbonStyle style = r.style;
            style.profile = r.stops;
            check(list.push(draws, 0, r.path, r.place, style), "every ribbon is taken");
        }
        const uint32_t count = draws.build(runs);
        check(ribbons.upload(list, draws, quads, W, H), "the ribbons are uploaded");
        const render::FieldRenderer fields;
        const render::MeshRenderer meshes;
        const render::FrameDraws all{quads, fields, meshes, std::span(runs).first(count), &ribbons};
        return golden_target::render(
            gpu,
            [&](WGPURenderPassEncoder pass) {
                for (uint32_t i = 0; i < times; ++i) drawn = render::draw_runs(pass, all);
            },
            W, H, field_golden::CLEAR, format);
    }
};

uint32_t apart(const Pixels& a, const Pixels& b, const Pixels* certain, std::size_t cells) {
    if (a.empty() || a.size() != b.size()) return W * H;
    uint32_t n = 0;
    for (std::size_t i = 0; i < a.size() / 4; ++i) {
        if (i / W / CELL * COLUMNS + i % W / CELL >= cells || (certain && (*certain)[i] == 0)) continue;
        int most = 0;
        for (std::size_t c = i * 4; c < i * 4 + 4; ++c) most = std::max(most, std::abs(int{a[c]} - int{b[c]}));
        n += most > static_cast<int>(TOLERANCE) ? 1u : 0u;
    }
    return n;
}

uint32_t apart(const Pixels& a, const Pixels& b) { return apart(a, b, nullptr, COLUMNS * ROWS); }

std::vector<Ribbon> crowd(uint32_t count, uint32_t each) {
    std::mt19937 bits(7);
    const auto upto = [&](uint32_t n) { return static_cast<float>(bits() % (n * 16)) / 16; };
    std::vector<Ribbon> out(count);
    for (uint32_t i = 0; i < count; ++i) {
        const float x = upto(W), y = upto(H), dx = upto(120) - 60, dy = upto(120) - 60;
        out[i].path = {{x, y}, {x + dx, y + dy}};
        out[i].style.fill = render::paint_solid((static_cast<uint32_t>(bits()) & 0xffffff00u) | 0x80u);
        out[i].style.width = 4 + upto(12);
        out[i].style.once = i % each == 0;
    }
    return out;
}

std::vector<Ribbon> layered(std::vector<Ribbon> ribbons) {
    for (Ribbon& r : ribbons) r.style.once = false;
    return ribbons;
}

void check_sheet(GpuContext& gpu, render::RibbonBuild build, WGPUTextureFormat color, const char* name) {
    const std::vector<Ribbon> scene = once_sheet();
    Kit kit({color, STENCIL});
    check(kit.init(gpu, build), "the renderers start");
    check(kit.ribbons.pipelines_created() == 3, "a stencil adds two pipelines");
    const bool srgb = color == SRGB;
    const Reference right = reference(scene, Rule::Right, srgb);
    const Pixels px = kit.shoot(gpu, scene);
    const uint32_t lost = apart(px, right.px, &right.certain, scene.size());
    check(kit.drawn == scene.size() * 2 + 1, "a ribbon is two draws and a run is cleaned by one");
    const auto unsure = static_cast<uint32_t>(std::count(right.certain.begin(), right.certain.end(), uint8_t{0}));
    std::printf("ribbon-golden: once %s: %u mismatched, %u left out\n", name, lost, unsure);
    check(lost == 0, "a ribbon covers itself once");
    check(unsure < 60, "the reference decides nearly every pixel");
    const struct {
        Rule rule;
        const char* name;
    } broken[] = {{Rule::LayeredOnce, "layers"}, {Rule::TouchedOnce, "no middle first"}, {Rule::LastOnce, "the last on top"}};
    for (const auto& b : broken) {
        const uint32_t n = apart(px, reference(scene, b.rule, srgb).px, &right.certain, scene.size());
        std::printf("ribbon-golden: once %s: control: %s %u\n", name, b.name, n);
        check(n > 10, "a broken reference diverges");
    }
}

void check_crowd(GpuContext& gpu, render::RibbonBuild build, const char* name) {
    Kit kit({UNORM, STENCIL});
    check(kit.init(gpu, build), "the renderers start");
    const std::vector<Ribbon> all = crowd(CROWD, 1), some = crowd(CROWD, 3);
    const Pixels want = kit.shoot(gpu, layered(all)), twice = kit.shoot(gpu, layered(all), 2);
    check(kit.drawn == 1, "ordinary ribbons stay one draw");
    const uint32_t lost = apart(kit.shoot(gpu, all), want);
    check(kit.drawn == CROWD * 2 + 4, "every 255 ribbons are cleaned once");
    const uint32_t again = apart(kit.shoot(gpu, all, 2), twice), mixed = apart(kit.shoot(gpu, some), want);
    check(kit.drawn == CROWD / 3 * 4, "ordinary ribbons are drawn between the others");
    std::printf("ribbon-golden: once crowd%s: %u mismatched, %u drawn twice, %u mixed; control: %u\n", name, lost, again,
                mixed, apart(want, twice));
    check(lost == 0 && again == 0 && mixed == 0, "ribbons do not cut one another");
    check(apart(want, twice) > W * H / 4, "the crowd overlaps");
}

void check_without(GpuContext& gpu, render::RibbonBuild build) {
    std::vector<Ribbon> scene = crowd(30, 3), rest;
    scene[0].place.at = scene[1].place.at = {9000, 0};
    std::ranges::copy_if(scene, std::back_inserter(rest), [](const Ribbon& r) { return !r.style.once; });
    for (const render::PassFormat& format : {render::PassFormat(UNORM), render::PassFormat(UNORM, WGPUTextureFormat_Depth24Plus)}) {
        Kit kit(format);
        check(kit.init(gpu, build) && kit.ribbons.pipelines_created() == 1, "no stencil, no more pipelines");
        const Pixels px = kit.shoot(gpu, scene);
        check(kit.ribbons.unstenciled() == 10 && kit.ribbons.culled() == 1, "ribbons without a stencil are counted apart");
        const bool taken = kit.ribbons.upload({kit.points, kit.shapes}, {kit.items, kit.keys}, kit.quads, W, 0);
        check(!taken && kit.ribbons.unstenciled() == 0, "a refused upload counts nothing");
        check(apart(px, kit.shoot(gpu, rest)) == 0, "the others are drawn as before");
        check(kit.ribbons.unstenciled() == 0 && kit.ribbons.culled() == 1, "every upload counts anew");
    }
    Kit kit({UNORM, STENCIL});
    check(kit.init(gpu, build), "the renderers start");
    scene = crowd(30, 1);
    const Pixels want = kit.shoot(gpu, scene);
    scene.insert(scene.begin() + 11, 2, scene[0]);
    scene[11].place.at = scene[12].place.at = {9000, 0};
    check(apart(kit.shoot(gpu, scene), want) == 0 && kit.drawn == 30 * 2 + 1, "a culled ribbon does not split the run");
    check(kit.ribbons.unstenciled() == 0 && kit.ribbons.culled() == 2, "with a stencil they are culled as the others");
}

} // namespace

int check_once(GpuContext& gpu, render::RibbonBuild build) {
    const bool cpu = build == render::RibbonBuild::Cpu;
    fails = 0;
    check_sheet(gpu, build, UNORM, cpu ? "unorm on cpu" : "unorm");
    check_sheet(gpu, build, SRGB, cpu ? "srgb on cpu" : "srgb");
    check_crowd(gpu, build, cpu ? " on cpu" : "");
    check_without(gpu, build);
    return fails;
}

} // namespace ribbon_golden
