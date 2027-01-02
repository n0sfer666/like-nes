#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>

#include "baked_ribbons.hpp"
#include "draw_runs.hpp"
#include "golden_target.hpp"
#include "ribbon_golden_baked.hpp"
#include "ribbon_lines.hpp"

namespace ribbon_golden {
namespace {

namespace gr = framework::graphics;

constexpr int TOLERANCE = 2;
constexpr uint32_t ROOM = 32, POINTS = 256;

render::ShapePlace place_of(const BakedWant& w, std::size_t cell) {
    return {{static_cast<float>(cell * CELL) + 32.3f, 31.8f},
            {static_cast<float>(std::cos(w.turn)), static_cast<float>(std::sin(w.turn))}, w.scale};
}

Reference layer(const std::vector<BakedWant>& want, std::size_t line, Rule rule, bool srgb) {
    std::vector<Ribbon> ribbons;
    for (std::size_t i = 0; i < want.size(); ++i) {
        const BakedWant& w = want[i];
        const BakedLine& l = w.lines[std::min(line, w.lines.size() - 1)];
        Ribbon r{w.name, l.path, place_of(w, i), w.style, w.stops};
        r.style.closed = l.closed;
        r.style.from = w.from;
        r.style.to = w.to;
        ribbons.push_back(std::move(r));
    }
    return reference(ribbons, rule, srgb);
}

Reference sheet_of(const std::vector<BakedWant>& want, Rule rule, bool srgb) {
    Reference out = layer(want, 0, rule, srgb);
    const Reference over = layer(want, 1, rule, srgb);
    for (std::size_t i = 0; i < out.certain.size(); ++i) {
        out.certain[i] = std::min(out.certain[i], over.certain[i]);
        if (std::equal(&over.px[i * 4], &over.px[i * 4] + 4, std::begin(field_golden::CLEAR))) continue;
        std::copy_n(&over.px[i * 4], 4, &out.px[i * 4]);
    }
    return out;
}

uint32_t apart(const std::vector<uint8_t>& px, const Reference& ref, const std::vector<uint8_t>& certain,
               std::size_t cells) {
    if (px.size() != ref.px.size()) return W * H;
    uint32_t out = 0;
    for (std::size_t y = 0; y < CELL; ++y)
        for (std::size_t x = 0; x < cells * CELL; ++x) {
            const std::size_t at = y * W + x;
            int worst = 0;
            for (std::size_t c = at * 4; c < at * 4 + 4; ++c) worst = std::max(worst, std::abs(int{px[c]} - int{ref.px[c]}));
            out += certain[at] != 0 && worst > TOLERANCE ? 1u : 0u;
        }
    return out;
}

bool expect(bool ok, const char* what) {
    if (!ok) std::printf("ribbon-golden: FAIL: baked: %s\n", what);
    return ok;
}

struct Frame {
    render::DrawItem items[ROOM];
    uint64_t keys[ROOM];
    render::RibbonPoint points[POINTS];
    render::RibbonShape shapes[ROOM];
    render::DrawRun runs[1];
    render::DrawList draws{items, keys};
    render::RibbonList list{points, shapes};

    bool fill(const gr::RibbonTable& ribbons, const gr::RecipeBook& book, const std::vector<BakedWant>& want) {
        draws.clear();
        list.clear();
        bool taken = true;
        for (std::size_t i = 0; i < want.size(); ++i) {
            const gr::RibbonView view = ribbons.find(want[i].name);
            if (view.row == nullptr) return false;
            gr::RibbonLook look = book.ribbon_look(view.row->recipe, gr::ribbon_box(*view.row));
            look.style.from = want[i].from;
            look.style.to = want[i].to;
            taken = gr::push_ribbon(list, draws, 0, view, place_of(want[i], i), look) && taken;
        }
        return draws.build(runs) == 1 && taken;
    }
};

bool target(GpuContext& gpu, const baked_ribbons::Book& baked, const gr::RecipeBook& book, bool srgb,
            render::RibbonBuild build) {
    const WGPUTextureFormat format = srgb ? WGPUTextureFormat_RGBA8UnormSrgb : WGPUTextureFormat_RGBA8Unorm;
    const std::vector<BakedWant> want = baked_sheet();
    const std::vector<uint8_t> image = field_golden::texels();
    render::QuadRenderer quads;
    render::RibbonRenderer renderer;
    Frame frame;
    watch_allocations();
    const bool filled = frame.fill(baked.ribbons, book, want);
    const long allocs = watched_allocations();
    if (!expect(filled && quads.init(gpu.device, gpu.queue, format, 1) &&
                    quads.add_texture(image.data(), field_golden::TEX, field_golden::TEX) &&
                    renderer.init(gpu.device, gpu.queue, format, ROOM, POINTS, build) &&
                    renderer.upload(frame.list, frame.draws, quads, W, H), "every baked ribbon is taken"))
        return false;
    const render::FieldRenderer fields;
    const render::MeshRenderer meshes;
    const render::FrameDraws all{quads, fields, meshes, frame.runs, &renderer};
    const std::vector<uint8_t> px = golden_target::render(
        gpu, [&](WGPURenderPassEncoder pass) { render::draw_runs(pass, all); }, W, H, field_golden::CLEAR, format);
    const Reference right = sheet_of(want, Rule::Right, srgb);
    const uint32_t wrong = apart(px, right, right.certain, want.size());
    const auto unsure = static_cast<uint32_t>(std::count(right.certain.begin(), right.certain.end(), uint8_t{0}));
    std::printf("ribbon-golden: baked%s: %s: %u mismatched, %u left out, %ld allocations\n",
                build == render::RibbonBuild::Cpu ? " on cpu" : "", srgb ? "srgb" : "unorm", wrong, unsure, allocs);
    bool ok = expect(wrong == 0, "a baked ribbon is the ribbon written by hand");
    ok = expect(allocs == 0, "drawing baked ribbons allocates nothing") && ok;
    for (const Rule rule : {Rule::OpenLoop, Rule::NoTint, Rule::NoMiterLimit, Rule::NoCaps, Rule::OtherAnchor,
                            Rule::NoDash, Rule::DashBackwards, Rule::FlatTexture, Rule::MirroredTexture,
                            Rule::TextureFromVisible})
        ok = expect(apart(px, sheet_of(want, rule, srgb), right.certain, want.size()) > 10, "a broken reference diverges") && ok;
    return ok;
}

} // namespace

int check_baked(GpuContext& gpu, render::RibbonBuild build) {
    baked_ribbons::Book baked;
    gr::RecipeBook book;
    std::string error;
    const gr::NamedTexture textures[] = {{"swatch", 0}};
    const bool ready = baked_ribbons::bake(baked_book(), baked, error) &&
                       book.load(baked.recipes, {textures, {}, &baked.shapes, &baked.ribbons}, error);
    if (!expect(ready, error.c_str())) return 1;
    const bool plain = target(gpu, baked, book, false, build);
    return target(gpu, baked, book, true, build) && plain ? 0 : 1;
}

} // namespace ribbon_golden
