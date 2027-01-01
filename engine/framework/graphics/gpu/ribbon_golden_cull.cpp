#include <cstdio>
#include <cstdlib>
#include <span>

#include "draw_runs.hpp"
#include "field_make.hpp"
#include "golden_target.hpp"
#include "ribbon_golden_cull.hpp"

namespace ribbon_golden {
namespace {

constexpr uint32_t PAD = 96;
constexpr int TOLERANCE = 2;

int fails = 0;

void check(bool ok, const char* what) {
    if (ok) return;
    std::printf("ribbon-golden: FAIL: %s\n", what);
    ++fails;
}

struct Shot {
    std::vector<uint8_t> px;
    uint32_t culled = 0, uploaded = 0, drawn = 0;
};

Shot shoot(GpuContext& gpu, const std::vector<Ribbon>& ribbons, render::RibbonBuild build, uint32_t pad) {
    const uint32_t w = WIDE + 2 * pad, h = HIGH + 2 * pad;
    const auto shift = static_cast<float>(pad);
    const WGPUTextureFormat format = WGPUTextureFormat_RGBA8Unorm;
    const uint8_t white[4] = {255, 255, 255, 255};
    const auto count = static_cast<uint32_t>(ribbons.size());
    render::QuadRenderer quads;
    render::RibbonRenderer renderer;
    if (!quads.init(gpu.device, gpu.queue, format, 1) || !quads.add_texture(white, 1, 1) ||
        !renderer.init(gpu.device, gpu.queue, format, count, count * 8, build))
        return {};
    std::vector<render::DrawItem> items(count + 1);
    std::vector<uint64_t> keys(count + 1);
    std::vector<render::RibbonPoint> points(std::size_t{count} * 8);
    std::vector<render::RibbonShape> shapes(count);
    render::DrawList draws(items, keys);
    render::RibbonList list(points, shapes);
    for (std::size_t i = 0; i < ribbons.size(); ++i) {
        render::RibbonStyle style = ribbons[i].style;
        style.profile = ribbons[i].stops;
        render::ShapePlace place = ribbons[i].place;
        place.at = {place.at.x + shift, place.at.y + shift};
        check(list.push(draws, i % 2 == 0 ? 0 : 2, ribbons[i].path, place, style), "every ribbon is taken");
    }
    const render::Quad outside{.x = -8, .y = -8, .w = 1, .h = 1, .tw = 1, .th = 1};
    check(draws.push(render::DrawKind::Quads, 1, {0, 1, 0}) && quads.upload({&outside, 1}, w, h),
          "a sprite splits the ribbons");
    render::DrawRun runs[3];
    const uint32_t made = draws.build(runs);
    check(renderer.upload(list, draws, quads, w, h), "the ribbons are uploaded");
    const render::FieldRenderer fields;
    const render::MeshRenderer meshes;
    const render::FrameDraws all{quads, fields, meshes, std::span(runs).first(made), &renderer};
    Shot shot{{}, renderer.culled(), renderer.uploaded(), 0};
    shot.px = golden_target::render(
        gpu, [&](WGPURenderPassEncoder pass) { shot.drawn = render::draw_runs(pass, all); }, w, h, field_golden::CLEAR,
        format);
    return shot;
}

std::vector<uint8_t> middle(const std::vector<uint8_t>& px) {
    constexpr uint32_t SHEET = WIDE + 2 * PAD;
    std::vector<uint8_t> out;
    if (px.size() != std::size_t{SHEET} * (HIGH + 2 * PAD) * 4) return out;
    for (uint32_t y = 0; y < HIGH; ++y) {
        const auto row = px.begin() + (std::ptrdiff_t{y + PAD} * SHEET + PAD) * 4;
        out.insert(out.end(), row, row + WIDE * 4);
    }
    return out;
}

bool apart(const uint8_t* a, const uint8_t* b) {
    for (int c = 0; c < 4; ++c)
        if (std::abs(int{a[c]} - int{b[c]}) > TOLERANCE) return true;
    return false;
}

bool touched(const std::vector<uint8_t>& px, uint32_t edge, int along) {
    for (int a = along - 8; a < along + 8; ++a)
        for (int deep = 0; deep < 4; ++deep) {
            const int far = static_cast<int>(edge == 0 ? WIDE : HIGH) - 1 - deep;
            const int x = edge == 0 ? far : edge == 2 ? deep : a, y = edge == 1 ? far : edge == 3 ? deep : a;
            if (apart(&px[(static_cast<std::size_t>(y) * WIDE + static_cast<std::size_t>(x)) * 4], field_golden::CLEAR))
                return true;
        }
    return false;
}

Shot same_as_uncut(GpuContext& gpu, const std::vector<Ribbon>& ribbons, render::RibbonBuild build, const char* name) {
    const Shot cut = shoot(gpu, ribbons, build, 0), whole = shoot(gpu, ribbons, build, PAD);
    const std::vector<uint8_t> right = middle(whole.px);
    check(!right.empty() && cut.px.size() == right.size(), "both frames are drawn");
    if (right.empty() || cut.px.size() != right.size()) return {};
    uint32_t lost = 0;
    for (std::size_t i = 0; i < right.size(); i += 4) lost += apart(&cut.px[i], &right[i]) ? 1u : 0u;
    std::printf("ribbon-golden: cull%s: %s: %u mismatched, %u of %zu culled\n",
                build == render::RibbonBuild::Cpu ? " on cpu" : "", name, lost, cut.culled, ribbons.size());
    check(lost == 0, "culling changes no pixel");
    check(whole.culled == 0, "the wide sheet keeps every ribbon");
    check(cut.culled + cut.uploaded == ribbons.size(), "a ribbon is either uploaded or culled");
    return cut;
}

void check_room(GpuContext& gpu, render::RibbonBuild build) {
    const render::Point line[] = {{0, 0}, {9, 0}};
    render::QuadRenderer quads;
    render::RibbonRenderer renderer;
    render::DrawItem items[3];
    uint64_t keys[3];
    render::RibbonPoint points[6];
    render::RibbonShape shapes[3];
    render::DrawRun runs[1];
    render::DrawList draws(items, keys);
    render::RibbonList list(points, shapes);
    render::RibbonStyle style;
    style.fill = render::paint_solid(0xffffffff);
    bool ready = quads.init(gpu.device, gpu.queue, WGPUTextureFormat_RGBA8Unorm, 1) &&
                 renderer.init(gpu.device, gpu.queue, WGPUTextureFormat_RGBA8Unorm, 3, 4, build);
    for (const float x : {9.0f, -900.0f}) ready = ready && list.push(draws, 0, line, {{x, 9}}, style);
    ready = ready && draws.build(runs) == 1 && renderer.upload(list, draws, quads, WIDE, HIGH);
    check(ready && renderer.uploaded() == 1 && renderer.culled() == 1, "one of two ribbons is culled");
    draws.clear();
    list.clear();
    for (const float x : {9.0f, -900.0f, -900.0f}) ready = ready && list.push(draws, 0, line, {{x, 9}}, style);
    check(ready && draws.build(runs) == 1 && !renderer.upload(list, draws, quads, WIDE, HIGH),
          "a culled ribbon still takes its room, so a refusal does not hang on the camera");
    check(renderer.uploaded() == 0 && renderer.culled() == 0, "a refused frame keeps no count of the last one");
}

} // namespace

int check_cull(GpuContext& gpu, render::RibbonBuild build) {
    fails = 0;
    const std::vector<Ribbon> edge = peeking_ribbons();
    const Shot peek = same_as_uncut(gpu, edge, build, "edges");
    check(peek.culled == 8 && peek.drawn == 3, "only what is out of sight is culled");
    for (uint32_t side = 0; side < 4 && !peek.px.empty(); ++side)
        for (const int along : {16, 48, 80}) check(touched(peek.px, side, along), "the widest part shows at the edge");
    const Shot many = same_as_uncut(gpu, ribbon_crowd(), build, "crowd");
    check(many.culled > CROWD / 4 && many.uploaded > CROWD / 4, "the crowd stands on both sides of the edge");
    const Shot none = shoot(gpu, {edge[1], edge[2]}, build, 0);
    check(none.culled == 2 && none.uploaded == 0 && none.drawn == 1, "a run out of sight is not a draw call");
    check_room(gpu, build);
    return fails;
}

} // namespace ribbon_golden
