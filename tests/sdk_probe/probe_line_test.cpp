#include <cstdint>
#include <cstdio>
#include <optional>
#include <string>
#include <vector>

#include "draw_runs.hpp"
#include "gpu.hpp"
#include "material_set.hpp"
#include "platform_args.hpp"
#include "probe_bundle.hpp"
#include "probe_offscreen.hpp"
#include "recipe_book.hpp"
#include "ribbon_lines.hpp"

namespace {

namespace gr = framework::graphics;
using probe::is;
using probe::SIDE;

int fails = 0;

bool check(bool ok, const std::string& what) {
    if (ok) return true;
    std::printf("probe-line: FAIL: %s\n", what.c_str());
    ++fails;
    return false;
}

struct Screen {
    probe::Bundle art, effects;
    gr::ShapeTable shapes;
    gr::RibbonTable ribbons;
    gr::RecipeTable recipes;
    gr::RecipeBook book;
    render::MaterialSet materials;
    render::QuadRenderer quads;
    render::FieldRenderer fields;
    render::MeshRenderer meshes;
    render::RibbonRenderer renderer;

    bool load(const GpuContext& gpu, render::RibbonBuild build) {
        const WGPUTextureFormat format = WGPUTextureFormat_RGBA8Unorm;
        if (!check(art.open("probe.bundle") && effects.open("effects.bundle"), "the bundles open")) return false;
        if (!check(art.table("shapes", shapes) && art.table("recipes", recipes) && art.table("ribbons", ribbons),
                   "the tables open"))
            return false;
        if (!check(quads.init(gpu.device, gpu.queue, format, 1, build) &&
                       renderer.init(gpu.device, gpu.queue, format, 2, 16, build) &&
                       quads.add_materials(effects.view, materials),
                   "the renderers start"))
            return false;
        const render::MaterialSet* const sets[] = {&materials};
        std::string error;
        const bool ok = book.load(recipes, {{}, sets, &shapes, &ribbons}, error);
        return check(ok, "the recipes find what they name: " + error);
    }
    ~Screen() {
        renderer.shutdown();
        quads.shutdown();
    }
};

std::vector<uint8_t> draw(const GpuContext& gpu, Screen& s, std::optional<float> split) {
    render::DrawItem items[2];
    uint64_t keys[2];
    render::DrawRun runs[2];
    render::RibbonPoint points[16];
    render::RibbonShape shapes[2];
    render::DrawList draws(items, keys);
    render::RibbonList list(points, shapes);
    const gr::RibbonView hook = s.ribbons.find("hook"), plate = s.ribbons.find("plate");
    if (!check(hook.row != nullptr && plate.row != nullptr, "the ribbon and the stroke are in the bundle")) return {};
    gr::RibbonLook way = s.book.ribbon_look(hook.row->recipe, gr::ribbon_box(*hook.row));
    const gr::RibbonLook rim = s.book.ribbon_look(plate.row->recipe, gr::ribbon_box(*plate.row));
    if (split) {
        const std::optional<uint32_t> slot = s.materials.slot(way.material.material, "split");
        if (!check(slot.has_value(), "the effect has its parameter")) return {};
        way.material.params.value[*slot] = *split;
    }
    check(gr::push_ribbon(list, draws, 0, hook, {{20, 20}}, way) &&
              gr::push_ribbon(list, draws, 1, plate, {{48, 48}}, rim),
          "the ribbon and the stroke are taken");
    const uint32_t count = draws.build(runs);
    check(count == 2 && s.renderer.upload(list, draws, s.quads, SIDE, SIDE), "two runs are uploaded");
    check(s.renderer.unshaded() == 0, "both have a pipeline of the effect");
    return probe::offscreen(gpu, [&](WGPURenderPassEncoder pass) {
        check(render::draw_runs(pass, {s.quads, s.fields, s.meshes, std::span(runs).first(count), &s.renderer}) == 2,
              "two draw calls");
    });
}

void compare(const GpuContext& gpu, render::RibbonBuild build) {
    Screen s;
    if (!s.load(gpu, build)) return;
    const std::vector<uint8_t> px = draw(gpu, s, {}), later = draw(gpu, s, 30.0f);
    check(is(px, 15, 10, 0, 0, 255) && is(px, 15, 14, 0, 255, 255), "the effect tells one side of the path from the other");
    check(is(px, 30, 10, 255, 0, 0) && is(px, 30, 24, 255, 255, 0) && is(px, 34, 24, 255, 0, 0) &&
              is(px, 34, 10, 255, 0, 0),
          "and measures the way through the corner");
    check(is(later, 30, 10, 0, 0, 255) && is(later, 34, 24, 255, 0, 0), "a parameter changes in the call");
    check(is(px, 39, 48, 77, 0, 246) && is(px, 56, 48, 246, 0, 77), "the effect paints the stroke across its box");
    check(is(px, 39, 44, 0, 0, 0) && is(px, 56, 51, 0, 0, 0), "between the dashes of the stroke there is nothing");
    check(is(px, 48, 48, 0, 0, 0) && is(px, 20, 24, 0, 0, 0), "nothing inside the stroke and beside the ribbon");
}

} // namespace

int main(int argc, char** argv) {
    platform::Args args(argc, argv);
    GpuContext gpu;
    if (!gpu.init(nullptr)) {
        std::printf("probe-line: FAIL: no GPU adapter\n");
        return 1;
    }
    compare(gpu, render::RibbonBuild::Auto);
    compare(gpu, render::RibbonBuild::Cpu);
    gpu.shutdown();
    std::printf("probe-line: %s\n", fails == 0 ? "PASS" : "FAIL");
    return fails == 0 ? 0 : 1;
}
