#include "effect_golden_bundle.hpp"

#include <cstdio>
#include <cstring>
#include <optional>
#include <string_view>
#include <utility>
#include <vector>

#include "bundle_lookup.hpp"
#include "bundle_view.hpp"
#include "bundle_writer.hpp"
#include "effect_golden.hpp"
#include "effect_golden_frame.hpp"
#include "golden_target.hpp"
#include "gpu.hpp"
#include "hash.hpp"
#include "material_bake.hpp"
#include "material_set.hpp"
#include "platform_fs.hpp"
#include "premultiply.hpp"

namespace effect_golden {
namespace {

constexpr std::string_view MATERIALS = R"(material | dissolve | fs_dissolve | alpha
param | edge_color | color | raw | 1, 1, 1, 1
param | threshold | scalar | fraction | 0
param | edge | scalar | fraction | 0.1
tex | noise | noise_rgba | 1 | data

material | tone | fs_tone | alpha
tex | tone | tone_rgba | 1
)";

constexpr std::string_view TONE = R"(
fn fs_tone(s: Sprite) -> vec4f {
    return aux_at(s) * sprite_color(s).a;
}
)";

uint64_t guid(std::string_view name) { return asset::fnv1a(name.data(), name.size()); }

class Region {
public:
    explicit Region(const std::vector<uint8_t>& bytes) : raw_(bytes.size() + asset::BASE_ALIGN) {
        if (bytes.empty()) return;
        std::size_t skip = 0;
        while (reinterpret_cast<uintptr_t>(raw_.data() + skip) % asset::BASE_ALIGN != 0) ++skip;
        std::memcpy(raw_.data() + skip, bytes.data(), bytes.size());
        opened_ = view_.open(raw_.data() + skip, bytes.size(), false);
    }
    Region(const Region&) = delete;
    Region& operator=(const Region&) = delete;

    bool opened() const { return opened_; }
    const asset::BundleView& view() const { return view_; }

private:
    std::vector<uint8_t> raw_;
    asset::BundleView view_;
    bool opened_ = false;
};

asset::AssetInput table(std::string_view name, std::vector<uint8_t> bytes) {
    const auto size = static_cast<uint32_t>(bytes.size());
    return {guid(name), asset::AssetType::Raw, asset::Codec::Raw, asset::Residency::Mmap,
            std::move(bytes), size};
}

std::vector<uint8_t> own_bundle(const std::string& dir, std::string materials, const Picture& tone) {
    std::string wgsl;
    std::vector<uint8_t> rows;
    mat::BakeError err;
    if (!platform::read_text(dir + "/sprite_effects.wgsl", wgsl) || !mat::bake_materials(materials, rows, err))
        return {};
    wgsl += TONE;
    std::vector<uint8_t> text(wgsl.begin(), wgsl.end());
    text.push_back(0);
    std::vector<uint8_t> px = tone.px;
    asset::premultiply_rgba8(px);
    const auto size = static_cast<uint32_t>(px.size());
    return asset::write_bundle({table("materials", std::move(rows)), table("effects.wgsl", std::move(text)),
                                {guid("tone_rgba"), asset::AssetType::Texture, asset::Codec::Raw,
                                 asset::Residency::Mmap, std::move(px), size, tone.w, tone.h,
                                 asset::TEX_FORMAT_RGBA8_UNORM}});
}

std::string unmarked() {
    std::string out{MATERIALS};
    const std::string_view mark = " | data";
    return out.erase(out.find(mark), mark.size());
}

std::vector<uint8_t> library_bytes() {
    std::vector<uint8_t> out;
    platform::read_bytes(platform::exe_dir() + "/" LIBRARY_BUNDLE, out);
    return out;
}

} // namespace

void bundle_target(GpuContext& gpu, const std::string& dir, WGPUTextureFormat format, const char* name) {
    const bool srgb = format == WGPUTextureFormat_RGBA8UnormSrgb;
    const Region library(library_bytes());
    asset::RgbaView noise;
    if (!library.opened() ||
        asset::raw_rgba8(library.view(), guid("noise_rgba"), noise) != asset::LookupFault::Ok) {
        check(false, "library.bundle opens and holds noise_rgba");
        return;
    }
    check(noise.data, "noise_rgba of the library is marked data");
    const std::size_t noise_size = std::size_t{noise.width} * noise.height * 4;
    const Pictures from = bundle_pictures({{noise.pixels, noise.pixels + noise_size}, noise.width, noise.height});
    const std::vector<Item> items = bundle_scene();
    std::vector<uint8_t> atlas = from.atlas.px;
    asset::premultiply_rgba8(atlas);
    render::QuadRenderer qr;
    if (!qr.init(gpu.device, gpu.queue, format, static_cast<uint32_t>(items.size())) ||
        !qr.add_texture(atlas.data(), from.atlas.w, from.atlas.h)) {
        check(false, "quad renderer");
        return;
    }
    render::MaterialSet sets[1];
    {
        const Region own(own_bundle(dir, std::string{MATERIALS}, from.tone));
        const Region colour(own_bundle(dir, unmarked(), from.tone));
        check(own.opened() && colour.opened(), "the game bundles are built");
        if (!own.opened() || !colour.opened()) return;
        check(!qr.add_materials(own.view(), sets[0]) && sets[0].count() == 0,
              "without the library its texture is missing");
        check(!qr.add_materials(colour.view(), sets[0], &library.view()) && sets[0].count() == 0,
              "a slot without the mark refuses the data texture of the library");
        if (!qr.add_materials(own.view(), sets[0], &library.view())) {
            check(false, "materials are loaded from two bundles");
            return;
        }
    }
    const Frame f = frame_of(items, sets);
    check(qr.upload(f.quads, W, H, f.params), "quads uploaded");
    const std::vector<uint8_t> px = golden_target::render(gpu, qr, f.runs, W, H, CLEAR, format);
    const uint32_t bad = differing(px, reference(from, items, srgb, Rule::Right));
    std::printf("effect-golden: %s: %u mismatched, %zu quad(s) in %zu run(s)\n", name, bad, f.quads.size(),
                f.runs.size());
    check(bad == 0, "GPU frame equals the CPU reference");
    controls({{Rule::NoiseDecoded, "noise decoded as sRGB"},
              {Rule::ToneRaw, "colour texture read as bytes"},
              {Rule::ToneStraight, "colour texture without alpha"},
              {Rule::ParamsShifted, "shifted params"},
              {Rule::FlipBlind, "no flip"}},
             from, items, px, srgb, name);
}

} // namespace effect_golden
