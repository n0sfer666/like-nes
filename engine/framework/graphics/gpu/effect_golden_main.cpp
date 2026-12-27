#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <optional>
#include <string>
#include <vector>

#include "effect_golden.hpp"
#include "effect_golden_library.hpp"
#include "golden_target.hpp"
#include "gpu.hpp"
#include "hash.hpp"
#include "material_cache.hpp"
#include "material_set.hpp"
#include "platform_args.hpp"
#include "premultiply.hpp"

namespace {

using namespace effect_golden;

constexpr int TOLERANCE = 2;
constexpr uint32_t CONTROL_PIXELS = 24;
constexpr const char* NOISE_NAME = "noise_rgba";
constexpr std::size_t SECOND_SET_FROM = 5;

int fails = 0;

void check(bool ok, const char* what) {
    if (ok) return;
    std::printf("effect-golden: FAIL: %s\n", what);
    ++fails;
}

const char* material_name(Effect e) {
    if (e == Effect::Flash) return "flash";
    if (e == Effect::Outline) return "outline";
    return "dissolve";
}

struct Frame {
    std::vector<render::Quad> quads;
    std::vector<render::QuadParams> params;
    std::vector<render::QuadRun> runs;
};

Frame frame_of(const std::vector<Item>& items, const render::MaterialSet (&sets)[2]) {
    Frame f;
    for (std::size_t i = 0; i < items.size(); ++i) {
        const Item& it = items[i];
        const render::MaterialSet& set = sets[i < SECOND_SET_FROM ? 0 : 1];
        const auto at = static_cast<uint32_t>(f.quads.size());
        const uint32_t material = it.effect == Effect::Plain
                                      ? render::NO_MATERIAL
                                      : set.find(material_name(it.effect)).value_or(render::NO_MATERIAL);
        if (f.runs.empty() || f.runs.back().material != material)
            f.runs.push_back({at, 0, 0, material, static_cast<uint32_t>(f.params.size())});
        ++f.runs.back().count;
        f.quads.push_back(it.quad);
        if (it.effect != Effect::Plain) f.params.push_back(it.params);
    }
    return f;
}

uint32_t differing(const std::vector<uint8_t>& a, const std::vector<uint8_t>& b) {
    if (a.size() != b.size()) return W * H;
    uint32_t n = 0;
    for (std::size_t i = 0; i < a.size(); i += 4) {
        bool same = true;
        for (std::size_t c = 0; c < 4; ++c) same = same && std::abs(int{a[i + c]} - int{b[i + c]}) <= TOLERANCE;
        n += same ? 0 : 1;
    }
    return n;
}

void refusals(render::QuadRenderer& qr, const Library& lib) {
    render::MaterialSet none;
    check(!qr.add_materials({&lib.table, lib.wgsl.c_str(), {}}, none),
          "a material whose texture was not given is refused");
    check(none.count() == 0 && !none.find("flash"), "a refused set names no material");
}

void names(const render::MaterialSet& set) {
    const std::optional<uint32_t> flash = set.find("flash"), gold = set.find("flash_gold");
    check(flash && gold && !set.find("flsh"), "a material is found by name and a typo is not");
    if (!flash || !gold) return;
    check(set.slot(*flash, "strength") == 4u && !set.slot(*flash, "thickness"), "a parameter is found by name");
    check(set.defaults(*gold).value[4] == 0.5f, "defaults of an instance come from its own row");
}

void controls(const std::vector<Item>& items, const std::vector<uint8_t>& px, bool srgb, const char* name) {
    const struct {
        Rule rule;
        const char* name;
    } broken[] = {{Rule::GammaMix, "mix in sRGB"},         {Rule::ScreenPixels, "outline in screen pixels"},
                  {Rule::NeighbourLeak, "neighbour cell"}, {Rule::NoiseDecoded, "noise decoded as sRGB"},
                  {Rule::ParamsShifted, "shifted params"}, {Rule::FlipBlind, "no flip"}};
    for (const auto& b : broken) {
        const uint32_t n = differing(px, reference(items, srgb, b.rule));
        std::printf("effect-golden: %s: control: %s %u\n", name, b.name, n);
        check(n > CONTROL_PIXELS, "a broken reference diverges");
    }
}

void target(GpuContext& gpu, const std::string& dir, WGPUTextureFormat format, const char* name) {
    const bool srgb = format == WGPUTextureFormat_RGBA8UnormSrgb;
    std::vector<uint8_t> atlas = atlas_straight();
    asset::premultiply_rgba8(atlas);
    const std::vector<uint8_t> aux = noise();
    const render::MaterialTexture textures[] = {
        {asset::fnv1a(NOISE_NAME, std::strlen(NOISE_NAME)), aux.data(), CELL, CELL}};
    const std::vector<Item> items = scene();
    render::QuadRenderer qr;
    render::MaterialSet sets[2];
    Library lib, reversed;
    if (!load(dir, lib) || !load_reversed(dir, reversed)) {
        check(false, "the libraries are baked");
        return;
    }
    if (!qr.init(gpu.device, gpu.queue, format, static_cast<uint32_t>(items.size())) ||
        !qr.add_texture(atlas.data(), ATLAS_W, ATLAS_H)) {
        check(false, "quad renderer");
        return;
    }
    refusals(qr, lib);
    if (!qr.add_materials({&lib.table, lib.wgsl.c_str(), textures}, sets[0]) ||
        !qr.add_materials({&reversed.table, reversed.wgsl.c_str(), textures}, sets[1])) {
        check(false, "both libraries are loaded");
        return;
    }
    spoil(lib);
    spoil(reversed);
    names(sets[0]);
    check(sets[0].find("flash") != sets[1].find("flash"), "two sets number their materials apart");
    const mat::Cache* caches[2] = {};
    for (std::size_t i = 0; i < 2; ++i) {
        caches[i] = qr.material_cache(sets[i].find("flash").value_or(render::NO_MATERIAL));
        check(caches[i] != nullptr && caches[i]->fallbacks() == 0, "no material falls back");
        if (caches[i] == nullptr) return;
        check(caches[i]->pipelines_created() == 3, "loading builds every pipeline");
    }
    const Frame f = frame_of(items, sets);
    check(qr.upload(f.quads, W, H, f.params), "quads uploaded");
    const std::vector<uint8_t> px = golden_target::render(gpu, qr, f.runs, W, H, CLEAR, format);
    check(caches[0]->pipelines_created() == 3 && caches[1]->pipelines_created() == 3,
          "a frame after loading builds no pipeline");
    const uint32_t bad = differing(px, reference(items, srgb, Rule::Right));
    std::printf("effect-golden: %s: %u mismatched, %zu quad(s) in %zu run(s)\n", name, bad, f.quads.size(),
                f.runs.size());
    check(bad == 0, "GPU frame equals the CPU reference");
    const std::size_t black = (std::size_t{4 + 4 * 4 + 2} * W + 4 + 2 * 4 + 2) * 4;
    check(px.size() > black && std::abs(int{px[black]} - 188) <= 1, "half a white flash on black is byte 188");
    controls(items, px, srgb, name);
    std::vector<render::QuadRun> beyond = {f.runs.front()};
    beyond.front().params = static_cast<uint32_t>(f.params.size());
    const std::vector<uint8_t> empty = golden_target::render(gpu, qr, beyond, W, H, CLEAR, format);
    check(differing(empty, reference({}, srgb, Rule::Right)) == 0, "a run past the loaded parameters is skipped");
}

} // namespace

int main(int argc, char** argv) {
    platform::Args utf8_argv(argc, argv);
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    std::string dir = "engine/material/library";
    if (argc == 3 && std::strcmp(argv[1], "--library") == 0) dir = argv[2];
    GpuContext gpu;
    if (!gpu.init(nullptr)) {
        std::printf("effect-golden: FAIL: no GPU adapter\n");
        return 1;
    }
    target(gpu, dir, WGPUTextureFormat_RGBA8Unorm, "unorm");
    target(gpu, dir, WGPUTextureFormat_RGBA8UnormSrgb, "srgb");
    gpu.shutdown();
    if (fails != 0) return 1;
    std::printf("effect-golden: PASS\n");
    return 0;
}
