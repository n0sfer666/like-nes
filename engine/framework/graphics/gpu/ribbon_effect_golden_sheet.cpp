#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <functional>

#include "field_make.hpp"
#include "ribbon_effect_golden.hpp"

namespace ribbon_effect_golden {
namespace {

using render::PaintKind;

constexpr Size SHEET{ribbon_golden::W, ribbon_golden::H};
constexpr uint32_t ROOM = ribbon_golden::COLUMNS * ribbon_golden::ROWS, POINTS = 1024;

using Dress = std::function<render::ShapeMaterial(Ribbon&, uint32_t)>;

uint32_t dye_of(uint32_t i) { return (0x30u + i * 5) << 24 | (0xf0u - i * 4) << 16 | (i * 37 % 200) << 8 | 0xffu; }

bool opaque_solid(const Ribbon& r) {
    return r.style.fill.kind == PaintKind::Solid && (r.style.fill.rgba & 0xffu) == 0xffu &&
           std::ranges::all_of(r.stops, [](const render::RibbonStop& s) { return s.rgba == 0xffffffffu; });
}

bool fill(Stage& s, const Dress& dress) {
    s.clear();
    bool ok = true;
    uint32_t at = 0;
    for (Ribbon r : ribbon_golden::sheet()) {
        const render::ShapeMaterial m = dress(r, at);
        ok = s.push(r, static_cast<int16_t>(at * 7 % 5), m) && ok;
        ++at;
    }
    return s.close(SHEET) && ok;
}

struct Difference {
    uint32_t pixels = 0;
    int worst = 0;
};

Difference compare(const std::vector<uint8_t>& a, const std::vector<uint8_t>& b) {
    if (a.size() != b.size() || a.empty()) return {SHEET.w * SHEET.h, 255};
    Difference out;
    for (std::size_t i = 0; i < a.size(); i += 4) {
        int worst = 0;
        for (std::size_t c = i; c < i + 4; ++c) worst = std::max(worst, std::abs(int{a[c]} - int{b[c]}));
        out.pixels += worst > 1 ? 1u : 0u;
        out.worst = std::max(out.worst, worst);
    }
    return out;
}

} // namespace

int check_sheet(GpuContext& gpu, render::RibbonBuild build, bool srgb) {
    const WGPUTextureFormat format = srgb ? WGPUTextureFormat_RGBA8UnormSrgb : WGPUTextureFormat_RGBA8Unorm;
    const char *name = srgb ? "srgb" : "unorm", *where = name_of(build);
    Stage s(ROOM, POINTS);
    if (!expect(s.init(gpu, build, format), "the stage and the effects are ready")) return 1;
    bool ok = expect(s.renderer.built_on_cpu() == (build == render::RibbonBuild::Cpu), "the ribbons are built where asked");
    const auto drawn = [&](const Dress& dress) {
        ok = expect(fill(s, dress), "every ribbon of the sheet is taken") && ok;
        ok = expect(s.renderer.unshaded() == 0, "every effect has a pipeline") && ok;
        return picture(gpu, s, SHEET, format);
    };
    const auto dyed = [&](uint32_t shift) {
        return [&s, shift](Ribbon& r, uint32_t i) {
            if (!opaque_solid(r)) return render::ShapeMaterial{};
            render::ShapeMaterial m = s.use("dye");
            const uint32_t c = dye_of(i + shift);
            for (uint32_t at = 0; at < 4; ++at) m.params.value[at] = static_cast<float>(c >> (24 - at * 8) & 0xffu) / 255;
            return m;
        };
    };
    const std::vector<uint8_t> plain = drawn([](Ribbon&, uint32_t) { return render::ShapeMaterial{}; });
    const std::vector<uint8_t> painted = drawn([](Ribbon& r, uint32_t i) {
        if (opaque_solid(r)) r.style.fill = render::paint_solid(dye_of(i));
        return render::ShapeMaterial{};
    });
    const Difference kept = compare(drawn([&](Ribbon&, uint32_t) { return s.use("keep"); }), plain);
    const Difference dye = compare(drawn(dyed(0)), painted);
    std::printf("ribbon-effect-golden: %s%s: keep: %u mismatched, worst %d\n", name, where, kept.pixels, kept.worst);
    std::printf("ribbon-effect-golden: %s%s: dye: %u mismatched, worst %d\n", name, where, dye.pixels, dye.worst);
    ok = expect(kept.pixels == 0, "an effect that keeps the paint keeps the picture") && ok;
    ok = expect(dye.pixels == 0, "an effect dyes the ribbon as a solid paint of that colour does") && ok;
    const uint32_t shifted = compare(drawn(dyed(1)), painted).pixels, blind = compare(plain, painted).pixels;
    std::printf("ribbon-effect-golden: %s%s: control: parameters of a neighbour %u, no effect %u\n", name, where, shifted,
                blind);
    return expect(shifted > 300 && blind > 300, "a wrong picture diverges") && ok ? 0 : 1;
}

int check_builds(GpuContext& gpu) {
    bool ok = true;
    for (const char* name : {"way", "box"}) {
        std::vector<uint8_t> px[2];
        for (const render::RibbonBuild build : {render::RibbonBuild::Auto, render::RibbonBuild::Cpu}) {
            Stage s(ROOM, POINTS);
            if (!expect(s.init(gpu, build), "the stage of both builds is ready")) return 1;
            render::ShapeMaterial m = s.use(name);
            m.params.value[0] = 120, m.params.value[1] = 60;
            ok = expect(fill(s, [&](Ribbon&, uint32_t) { return m; }), "the sheet is taken by both builds") && ok;
            px[build == render::RibbonBuild::Cpu ? 1 : 0] = picture(gpu, s, SHEET);
        }
        const Difference d = compare(px[0], px[1]);
        std::printf("ribbon-effect-golden: builds: %s: %u mismatched, worst %d\n", name, d.pixels, d.worst);
        ok = expect(d.pixels == 0, "an effect sees the same on both builds") && ok;
    }
    return ok ? 0 : 1;
}

} // namespace ribbon_effect_golden
