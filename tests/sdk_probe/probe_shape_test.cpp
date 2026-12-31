#include <cstdint>
#include <cstdio>
#include <optional>
#include <string>
#include <vector>

#include "bundle_lookup.hpp"
#include "draw_runs.hpp"
#include "field_make.hpp"
#include "gpu.hpp"
#include "hash.hpp"
#include "material_set.hpp"
#include "platform_args.hpp"
#include "platform_fs.hpp"
#include "platform_io.hpp"
#include "probe_offscreen.hpp"
#include "recipe_book.hpp"
#include "shape_meshes.hpp"

namespace {

namespace gr = framework::graphics;
using probe::is;
using probe::SIDE;

int fails = 0;

bool check(bool ok, const std::string& what) {
    if (ok) return true;
    std::printf("probe-shape: FAIL: %s\n", what.c_str());
    ++fails;
    return false;
}

struct Bundle {
    platform::MappedFile file;
    asset::BundleView view;

    bool open(const char* name) {
        return file.open(platform::exe_dir() + "/" + name) && view.open(file.data(), file.size(), false);
    }
    template <typename Table>
    bool table(std::string_view name, Table& out) const {
        const uint8_t* data = nullptr;
        std::size_t size = 0;
        return asset::raw_table(view, asset::fnv1a(name.data(), name.size()), data, size) == asset::LookupFault::Ok &&
               out.open(data, size);
    }
};

struct Screen {
    Bundle art, effects;
    gr::ShapeTable shapes;
    gr::RecipeTable recipes;
    gr::RecipeBook book;
    render::MaterialSet materials;
    render::QuadRenderer quads;
    render::FieldRenderer field_renderer;
    render::MeshRenderer mesh_renderer;

    bool load(const GpuContext& gpu) {
        const WGPUTextureFormat format = WGPUTextureFormat_RGBA8Unorm;
        if (!check(art.open("probe.bundle") && effects.open("effects.bundle"), "the bundles open")) return false;
        if (!check(art.table("shapes", shapes) && art.table("recipes", recipes), "shapes and recipes open")) return false;
        if (!check(quads.init(gpu.device, gpu.queue, format, 1) &&
                       field_renderer.init(gpu.device, gpu.queue, format, 2, 2) &&
                       mesh_renderer.init(gpu.device, gpu.queue, format, 2) && gr::load_shapes(mesh_renderer, shapes) &&
                       quads.add_materials(effects.view, materials),
                   "the renderers start"))
            return false;
        const render::MaterialSet* const sets[] = {&materials};
        std::string error;
        const bool ok = book.load(recipes, {{}, sets, &shapes}, error);
        return check(ok, "the recipes find what they name: " + error);
    }
};

std::vector<uint8_t> draw(const GpuContext& gpu, Screen& s, std::optional<float> amount) {
    render::DrawItem items[2];
    uint64_t keys[2];
    render::DrawRun runs[2];
    render::MeshInstance instances[2];
    render::FieldCell cells[2];
    render::ShapeInstance live[2];
    render::QuadParams mesh_params[2], field_params[2];
    render::DrawList draws(items, keys);
    render::MeshList meshes(instances, mesh_params);
    render::FieldList fields(cells, live, field_params);
    const uint32_t badge = s.shapes.index_of("badge");
    const gr::ShapeRow* row = s.shapes.shape(badge).row;
    if (!check(row != nullptr, "the badge is in the bundle")) return {};
    const render::Field box = render::field_rect({}, 12, 12);
    gr::Look baked = s.book.look(row->recipe, gr::shape_box(*row));
    gr::Look by_name = s.book.look(s.recipes.index_of("dusk"), render::field_bounds({&box, 1}));
    if (amount) {
        const std::optional<uint32_t> slot = s.materials.slot(baked.material.material, "amount");
        if (!check(slot.has_value(), "the effect has its parameter")) return {};
        baked.material.params.value[*slot] = by_name.material.params.value[*slot] = *amount;
    }
    check(meshes.push(draws, 0, badge, {{16, 32}}, baked.fill, baked.soft, baked.material) &&
              fields.push(draws, 0, box, {{48, 32}}, {.fill = by_name.fill}, by_name.material),
          "the badge and a live box are taken");
    const uint32_t count = draws.build(runs);
    check(count == 2 && s.mesh_renderer.upload(meshes, draws, s.quads, SIDE, SIDE) &&
              s.field_renderer.upload(fields, draws, s.quads, SIDE, SIDE),
          "two runs are uploaded");
    check(s.mesh_renderer.unshaded() == 0 && s.field_renderer.unshaded() == 0, "both have a pipeline of the effect");
    return probe::offscreen(gpu, [&](WGPURenderPassEncoder pass) {
        check(render::draw_runs(pass, s.quads, s.field_renderer, s.mesh_renderer, std::span(runs).first(count)) == 2,
              "two draw calls");
    });
}

void compare(const GpuContext& gpu, Screen& s) {
    const std::vector<uint8_t> swapped = draw(gpu, s, {}), plain = draw(gpu, s, 0.0f);
    check(is(swapped, 5, 32, 71, 0, 248) && is(swapped, 26, 32, 248, 0, 71), "the effect of the game paints the badge");
    check(is(swapped, 37, 32, 71, 0, 248) && is(swapped, 58, 32, 248, 0, 71), "and a live shape by the same recipe");
    check(is(plain, 5, 32, 248, 0, 71) && is(plain, 58, 32, 71, 0, 248), "a parameter changes in the call");
    check(is(swapped, 16, 32, 0, 0, 0) && is(swapped, 2, 32, 0, 0, 0) && is(swapped, 16, 18, 0, 0, 0),
          "nothing in the hole and outside");
}

} // namespace

int main(int argc, char** argv) {
    platform::Args args(argc, argv);
    GpuContext gpu;
    if (!gpu.init(nullptr)) {
        std::printf("probe-shape: FAIL: no GPU adapter\n");
        return 1;
    }
    {
        Screen screen;
        if (screen.load(gpu)) compare(gpu, screen);
        screen.mesh_renderer.shutdown();
        screen.field_renderer.shutdown();
        screen.quads.shutdown();
    }
    gpu.shutdown();
    std::printf("probe-shape: %s\n", fails == 0 ? "PASS" : "FAIL");
    return fails == 0 ? 0 : 1;
}
