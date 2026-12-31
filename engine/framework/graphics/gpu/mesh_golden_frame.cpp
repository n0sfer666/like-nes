#include <algorithm>
#include <cstdio>
#include <cstdlib>

#include "field_make.hpp"
#include "golden_target.hpp"
#include "mesh_golden.hpp"
#include "mesh_golden_stage.hpp"

namespace mesh_golden {
namespace {

constexpr uint32_t SIDE = 64;
constexpr render::ShapePlace MIDDLE{{32, 32}};

bool is(const std::vector<uint8_t>& px, uint32_t x, uint32_t y, int r, int g, int b) {
    const std::size_t at = (std::size_t{y} * SIDE + x) * 4;
    if (px.size() < at + 4) return false;
    return std::abs(px[at] - r) <= 2 && std::abs(px[at + 1] - g) <= 2 && std::abs(px[at + 2] - b) <= 2;
}

bool blank(const std::vector<uint8_t>& px) {
    for (std::size_t i = 0; i < px.size(); ++i)
        if (px[i] != field_golden::CLEAR[i % 4]) return false;
    return !px.empty();
}

std::vector<uint8_t> shoot(GpuContext& gpu, const Stage& s, uint32_t& drawn) {
    return golden_target::render(gpu, [&](WGPURenderPassEncoder pass) { drawn = s.draw(pass); }, SIDE, SIDE,
                                 field_golden::CLEAR);
}

} // namespace

int check_order(GpuContext& gpu, const Baked& baked) {
    const uint32_t box = baked.table.index_of("box"), cross = baked.table.index_of("cross");
    Stage s(16);
    if (!expect(s.init(gpu, baked), "the order stage starts")) return 1;
    s.meshes.push(s.draws, 2, cross, MIDDLE, render::paint_solid(0x0000ffff));
    s.meshes.push(s.draws, 0, box, MIDDLE, render::paint_solid(0xff0000ff));
    s.fields.push(s.draws, 1, render::field_circle({}, 12), MIDDLE, {.fill = render::paint_solid(0x00ff00ff)});
    s.meshes.push(s.draws, 0, cross, {{32, 32}, {1, 0}, 0.5f}, render::paint_solid(0xffff00ff));
    bool ok = expect(s.close(SIDE, SIDE), "meshes and a field are uploaded");
    uint32_t drawn = 0;
    const std::vector<uint8_t> px = shoot(gpu, s, drawn);
    ok = expect(s.built == 3 && s.draws.breaks(render::DrawBreak::Kind) == 2, "a field between layers breaks the run") && ok;
    ok = expect(drawn == 4, "two meshes of one run are two draws") && ok;
    ok = expect(is(px, 32, 32, 0, 0, 255), "the upper mesh is on top") && ok;
    ok = expect(is(px, 38, 38, 0, 255, 0), "the field covers the lower meshes") && ok;
    ok = expect(is(px, 46, 41, 255, 0, 0), "the lower mesh shows around") && ok;
    return ok ? 0 : 1;
}

int check_neck(GpuContext& gpu, const Baked& baked) {
    const render::ShapePlace place{{32.3f, 31.8f}, {0.96f, 0.28f}};
    std::vector<uint8_t> px[2];
    bool ok = true;
    for (uint32_t i = 0; i < 2; ++i) {
        Stage s(1);
        uint32_t drawn = 0;
        const uint32_t mesh = baked.table.index_of(i == 0 ? "bar" : "dumbbell");
        ok = expect(s.init(gpu, baked) && s.meshes.push(s.draws, 0, mesh, place, render::paint_solid(0xffffffff)) &&
                        s.close(SIDE, SIDE),
                    "a neck and a bar are uploaded") && ok;
        px[i] = shoot(gpu, s, drawn);
    }
    int worst = 0, brightest = 0;
    for (std::size_t y = 0; y < SIDE; ++y)
        for (std::size_t at = (y * SIDE + 24) * 4; at < (y * SIDE + 40) * 4; ++at) {
            worst = std::max(worst, std::abs(int{px[0][at]} - int{px[1][at]}));
            if (at % 4 == 0) brightest = std::max(brightest, int{px[0][at]});
        }
    std::printf("mesh-golden: neck: worst %d of %d\n", worst, brightest);
    return expect(brightest > 60 && worst <= 3, "a neck between blocks is as faint as a lone bar") && ok ? 0 : 1;
}

int check_ink(GpuContext& gpu, const Baked& baked) {
    struct Job {
        const char* name;
        uint32_t from;
        uint32_t to;
        double area;
        double slack;
        std::vector<uint32_t> deep;
    };
    const Job jobs[] = {{"wedge", 0, SIDE, 200, 2, {32, 40, 48}},
                        {"blunt", 0, SIDE, 244, 2, {32, 40, 48}},
                        {"worn", 0, SIDE, 399.98, 2, {24, 32, 40}},
                        {"bottle", 0, SIDE, 196.8, 2, {36, 40, 48}},
                        {"channel", 24, 40, 6.4, 0.3, {}}};
    bool ok = true;
    for (const Job& job : jobs) {
        Stage s(1);
        uint32_t drawn = 0;
        ok = expect(s.init(gpu, baked) &&
                        s.meshes.push(s.draws, 0, baked.table.index_of(job.name), {{32.3f, 31.8f}, {1, 0}},
                                      render::paint_solid(0xffffffff)) &&
                        s.close(SIDE, SIDE),
                    "a thinning shape is uploaded") && ok;
        const std::vector<uint8_t> px = shoot(gpu, s, drawn);
        const double clear = field_golden::CLEAR[0];
        double ink = 0;
        for (std::size_t y = 0; y < SIDE; ++y)
            for (std::size_t x = job.from; x < job.to; ++x) ink += (px[(y * SIDE + x) * 4] - clear) / (255.0 - clear);
        std::printf("mesh-golden: %s: ink %.2f of %.2f\n", job.name, ink, job.area);
        ok = expect(std::abs(ink - job.area) < job.slack, "a thinning shape keeps its area") && ok;
        for (const uint32_t x : job.deep)
            ok = expect(is(px, x, 32, 255, 255, 255), "the body behind a thin part is opaque") && ok;
    }
    return ok ? 0 : 1;
}

int check_again(GpuContext& gpu, const Baked& baked) {
    const uint32_t box = baked.table.index_of("box");
    Stage s(8);
    if (!expect(s.init(gpu, baked), "the stage starts")) return 1;
    uint32_t drawn = 0;
    s.meshes.push(s.draws, 0, box, MIDDLE, render::paint_solid(0xffffffff));
    bool ok = expect(s.close(SIDE, SIDE) && framework::graphics::load_shapes(s.renderer, baked.table),
                     "meshes are loaded over an uploaded frame");
    ok = expect(blank(shoot(gpu, s, drawn)) && drawn == 0, "a frame uploaded for the old meshes is dropped") && ok;
    ok = expect(s.close(SIDE, SIDE), "the frame is uploaded again") && ok;
    ok = expect(is(shoot(gpu, s, drawn), 32, 32, 255, 255, 255) && drawn == 1, "and drawn with the new meshes") && ok;
    s.renderer.shutdown();
    ok = expect(blank(shoot(gpu, s, drawn)) && drawn == 0, "a stopped renderer draws nothing") && ok;
    ok = expect(s.renderer.init(gpu.device, gpu.queue, WGPUTextureFormat_RGBA8Unorm, 8) &&
                    framework::graphics::load_shapes(s.renderer, baked.table) && s.close(SIDE, SIDE),
                "a renderer starts again") && ok;
    ok = expect(is(shoot(gpu, s, drawn), 32, 32, 255, 255, 255) && drawn == 1, "and draws") && ok;
    return ok ? 0 : 1;
}

int check_missing(GpuContext& gpu, const Baked& baked) {
    const uint32_t box = baked.table.index_of("box");
    Stage s(8);
    if (!expect(s.init(gpu, baked), "the missing stage starts")) return 1;
    uint32_t drawn = 0;
    s.meshes.push(s.draws, 0, baked.table.count(), MIDDLE, render::paint_solid(0xffffffff));
    bool ok = expect(s.close(SIDE, SIDE) && s.renderer.missing() == 1, "an unknown mesh is counted");
    ok = expect(blank(shoot(gpu, s, drawn)) && drawn == 0, "and draws nothing") && ok;
    s.meshes.push(s.draws, 1, box, MIDDLE, render::paint_solid(0xffffffff));
    ok = expect(s.close(SIDE, SIDE), "a known mesh joins it") && ok;
    ok = expect(is(shoot(gpu, s, drawn), 32, 32, 255, 255, 255) && drawn == 1, "and is still drawn") && ok;
    s.clear();
    s.meshes.push(s.draws, 0, box, MIDDLE, render::paint_texture(9, -16, -10, 32, 20, 0, 0, 1, 1));
    ok = expect(s.close(SIDE, SIDE) && s.renderer.untextured() == 1, "a missing texture is counted") && ok;
    ok = expect(blank(shoot(gpu, s, drawn)), "and leaves the picture alone") && ok;

    const render::MeshVertex corner[3] = {};
    const uint16_t order[3] = {0, 1, 2}, wild[3] = {0, 1, 3};
    const render::MeshPart good{0, 3, 0, 3}, late{1, 3, 0, 3}, open{0, 3, 0, 2}, far{0, 3, 1, 3};
    ok = expect(!s.renderer.load(corner, wild, {&good, 1}), "an index past its vertices is refused") && ok;
    for (const render::MeshPart& part : {late, open, far})
        ok = expect(!s.renderer.load(corner, order, {&part, 1}), "a part outside its arrays is refused") && ok;
    ok = expect(!s.renderer.load(corner, order, {}), "no parts are refused") && ok;
    ok = expect(s.renderer.mesh_count() == baked.table.count(), "a refused load keeps the old meshes") && ok;
    ok = expect(s.renderer.load(corner, order, {&good, 1}) && s.renderer.mesh_count() == 1, "a good load replaces them") && ok;
    render::MeshRenderer idle;
    ok = expect(!framework::graphics::load_shapes(idle, baked.table), "a renderer without a device takes nothing") && ok;
    ok = expect(!framework::graphics::load_shapes(s.renderer, {}), "an empty table is refused") && ok;
    return ok ? 0 : 1;
}

} // namespace mesh_golden
