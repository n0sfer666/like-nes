#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <random>
#include <span>

#include "draw_runs.hpp"
#include "field_make.hpp"
#include "golden_target.hpp"
#include "ribbon_golden.hpp"

namespace ribbon_golden {
namespace {

constexpr uint32_t SIDE = 192, EACH = 40, ROUNDS = 3;
constexpr render::MeshVertex CORNERS[] = {{-16, -16, 4, 20}, {16, -16, 4, 20}, {16, 16, 4, 20}, {-16, 16, 4, 20}};
constexpr uint16_t ORDER[] = {0, 1, 2, 0, 2, 3};
constexpr render::MeshPart BOX{0, 4, 0, 6, 0};

int fails = 0;

void check(bool ok, const char* what) {
    if (ok) return;
    std::printf("ribbon-golden: FAIL: %s\n", what);
    ++fails;
}

class Dice {
public:
    explicit Dice(uint32_t seed) : bits_(seed) {}
    uint32_t upto(uint32_t n) { return static_cast<uint32_t>(bits_() % n); }
    float between(float a, float b) { return a + (b - a) * static_cast<float>(upto(4097)) / 4096; }
    render::Point spot() {
        const float x = between(0, SIDE);
        return {x, between(0, SIDE)};
    }
    render::ShapePaint paint() {
        const uint32_t colour = static_cast<uint32_t>(bits_()) & 0xffffff00u;
        return render::paint_solid(colour | (upto(3) == 0 ? 0x80u : 0xffu));
    }

private:
    std::mt19937 bits_;
};

struct Lists {
    Lists() : items(EACH * 2), keys(EACH * 2), runs(EACH * 2), instances(EACH), points(EACH * 3), shapes(EACH) {}

    std::vector<render::DrawItem> items;
    std::vector<uint64_t> keys;
    std::vector<render::DrawRun> runs;
    std::vector<render::MeshInstance> instances;
    std::vector<render::RibbonPoint> points;
    std::vector<render::RibbonShape> shapes;
    render::DrawList draws{items, keys};
    render::MeshList meshes{instances};
    render::RibbonList ribbons{points, shapes};
    uint32_t built = 0;

    bool fill(uint32_t seed) {
        Dice dice(seed);
        bool ok = true;
        for (uint32_t i = 0; i < EACH; ++i) {
            const auto under = static_cast<int16_t>(dice.upto(8)), over = static_cast<int16_t>(dice.upto(8));
            ok = meshes.push(draws, under, 0, {dice.spot()}, dice.paint()) && ok;
            const render::Point path[] = {dice.spot(), dice.spot(), dice.spot()};
            render::RibbonStyle style;
            style.fill = dice.paint();
            style.width = dice.between(4, 20);
            ok = ribbons.push(draws, over, path, {}, style) && ok;
        }
        built = draws.build(runs);
        return ok;
    }
};

struct Kit {
    explicit Kit(const render::PassFormat& target) : format(target) {}

    render::PassFormat format;
    render::QuadRenderer quads;
    render::FieldRenderer fields;
    render::MeshRenderer meshes;
    render::RibbonRenderer ribbons;

    bool init(const GpuContext& gpu, render::RibbonBuild build) {
        const uint8_t white[4] = {255, 255, 255, 255};
        return quads.init(gpu.device, gpu.queue, format, 1) && quads.add_texture(white, 1, 1) &&
               meshes.init(gpu.device, gpu.queue, format, EACH) && meshes.load(CORNERS, ORDER, {&BOX, 1}) &&
               ribbons.init(gpu.device, gpu.queue, format, EACH, EACH * 3, build);
    }
    std::vector<uint8_t> shoot(GpuContext& gpu, const Lists& lists, bool with_ribbons, render::RunsSkipped& skipped) {
        if (!meshes.upload(lists.meshes, lists.draws, quads, SIDE, SIDE) ||
            !ribbons.upload(lists.ribbons, lists.draws, quads, SIDE, SIDE))
            return {};
        const render::FrameDraws all{quads, fields, meshes, std::span(lists.runs).first(lists.built),
                                     with_ribbons ? &ribbons : nullptr};
        return golden_target::render(
            gpu, [&](WGPURenderPassEncoder pass) { render::draw_runs(pass, all, {}, &skipped); }, SIDE, SIDE,
            field_golden::CLEAR, format);
    }
};

uint32_t apart(const std::vector<uint8_t>& a, const std::vector<uint8_t>& b) {
    if (a.empty() || a.size() != b.size()) return SIDE * SIDE;
    uint32_t n = 0;
    for (std::size_t at = 0; at < a.size(); at += 4) {
        int most = 0;
        for (std::size_t c = at; c < at + 4; ++c) most = std::max(most, std::abs(int{a[c]} - int{b[c]}));
        n += most > 1 ? 1u : 0u;
    }
    return n;
}

} // namespace

int check_depth(GpuContext& gpu, render::RibbonBuild build) {
    fails = 0;
    Kit flat(WGPUTextureFormat_RGBA8Unorm), deep({WGPUTextureFormat_RGBA8Unorm, WGPUTextureFormat_Depth24Plus});
    check(flat.init(gpu, build) && deep.init(gpu, build), "the renderers start with a depth and without");
    uint32_t lost = 0, bare = 0, middles = 0;
    for (uint32_t seed = 1; seed <= ROUNDS && fails == 0; ++seed) {
        Lists lists;
        check(lists.fill(seed), "every mesh and ribbon is taken");
        render::RunsSkipped none, all;
        const std::vector<uint8_t> want = flat.shoot(gpu, lists, true, none);
        lost += apart(want, deep.shoot(gpu, lists, true, none));
        check(none.ribbons == 0, "no ribbon is skipped");
        bare += apart(want, deep.shoot(gpu, lists, false, all));
        check(all.ribbons == EACH && all.passes == 0, "ribbons without a renderer are counted");
        middles += deep.meshes.middles();
    }
    std::printf("ribbon-golden: depth%s: %u mismatched, %u middles; control: without ribbons %u\n",
                build == render::RibbonBuild::Cpu ? " on cpu" : "", lost, middles, bare);
    check(lost == 0, "a depth changes no pixel among meshes");
    check(middles > EACH && bare > SIDE * SIDE / 2, "opaque meshes and ribbons share the frame");
    return fails;
}

} // namespace ribbon_golden
