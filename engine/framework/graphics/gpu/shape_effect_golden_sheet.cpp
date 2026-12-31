#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <functional>

#include "field_make.hpp"
#include "shape_effect_golden.hpp"

namespace shape_effect_golden {
namespace {

using mesh_golden::Stage;
using render::PaintKind;

constexpr uint32_t W = field_golden::W, H = field_golden::H * 2;
constexpr uint32_t ROOM = 128, FIELD_ROOM = 128;

struct Item {
    render::ShapePaint fill;
    render::ShapeMaterial material;
};
using Dress = std::function<Item(const render::ShapePaint&, uint32_t)>;

uint32_t dye_of(uint32_t i) { return (0x30u + i * 5) << 24 | (0xf0u - i * 4) << 16 | (i * 37 % 200) << 8 | 0xffu; }

bool opaque_solid(const render::ShapePaint& fill) {
    return fill.kind == PaintKind::Solid && (fill.rgba & 0xffu) == 0xffu;
}

bool fill(Stage& s, const mesh_golden::Baked& baked, const mesh_golden::Sheet& sheet, const Dress& dress) {
    bool ok = true;
    uint32_t at = 0;
    for (std::size_t i = 0; i < sheet.shapes.size(); ++i, ++at) {
        const field_golden::Shape& shape = sheet.shapes[i];
        const Item item = dress(shape.style.fill, at);
        ok = s.meshes.push(s.draws, static_cast<int16_t>(at * 7 % 5), baked.table.index_of(sheet.names[i].c_str()),
                           shape.place, item.fill, shape.style.soft, item.material) && ok;
    }
    for (field_golden::Shape shape : field_golden::scene()) {
        std::vector<render::Field> fields;
        for (const field_golden::Part& part : shape.parts) fields.push_back(part.field);
        const Item item = dress(shape.style.fill, at);
        shape.style.fill = item.fill;
        shape.place.at.y += static_cast<float>(field_golden::H);
        ok = s.fields.push(s.draws, static_cast<int16_t>(at * 7 % 5), fields, shape.place, shape.style, item.material) &&
             ok;
        ++at;
    }
    return ok;
}

struct Difference {
    uint32_t pixels = 0;
    int worst = 0;
};

Difference compare(const std::vector<uint8_t>& a, const std::vector<uint8_t>& b) {
    if (a.size() != b.size() || a.empty()) return {W * H, 255};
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

int check_sheet(GpuContext& gpu, const mesh_golden::Baked& baked, const mesh_golden::Sheet& sheet, bool srgb) {
    const WGPUTextureFormat format = srgb ? WGPUTextureFormat_RGBA8UnormSrgb : WGPUTextureFormat_RGBA8Unorm;
    const char* name = srgb ? "srgb" : "unorm";
    Stage s(ROOM, FIELD_ROOM);
    render::MaterialSet set;
    if (!expect(open(s, gpu, baked, set, format), "the stage and the effects are ready")) return 1;
    bool ok = true;
    const auto drawn = [&](const Dress& dress) {
        s.clear();
        ok = expect(fill(s, baked, sheet, dress) && s.close(W, H), "every shape of the sheets is taken") && ok;
        ok = expect(s.renderer.unshaded() == 0 && s.field_renderer.unshaded() == 0, "every effect has a pipeline") && ok;
        return picture(gpu, s, W, H, format);
    };
    const auto keep = [&](const render::ShapePaint& f, uint32_t) {
        return Item{f, f.kind == PaintKind::None ? render::ShapeMaterial{} : use(set, "keep")};
    };
    const auto dyed = [&](uint32_t shift) {
        return [&set, shift](const render::ShapePaint& f, uint32_t i) {
            if (!opaque_solid(f)) return Item{f, {}};
            render::ShapeMaterial m = use(set, "dye");
            const uint32_t c = dye_of(i + shift);
            for (uint32_t at = 0; at < 4; ++at) m.params.value[at] = static_cast<float>(c >> (24 - at * 8) & 0xffu) / 255;
            return Item{f, m};
        };
    };
    const std::vector<uint8_t> plain = drawn([](const render::ShapePaint& f, uint32_t) { return Item{f, {}}; });
    const std::vector<uint8_t> painted = drawn([](const render::ShapePaint& f, uint32_t i) {
        return Item{opaque_solid(f) ? render::paint_solid(dye_of(i)) : f, {}};
    });
    const Difference kept = compare(drawn(keep), plain), dye = compare(drawn(dyed(0)), painted);
    std::printf("shape-effect-golden: %s: keep: %u mismatched, worst %d\n", name, kept.pixels, kept.worst);
    std::printf("shape-effect-golden: %s: dye: %u mismatched, worst %d\n", name, dye.pixels, dye.worst);
    ok = expect(kept.pixels == 0, "an effect that keeps the paint keeps the picture") && ok;
    ok = expect(dye.pixels == 0, "an effect dyes the shape as a solid paint of that colour does") && ok;
    const uint32_t shifted = compare(drawn(dyed(1)), painted).pixels, blind = compare(plain, painted).pixels;
    std::printf("shape-effect-golden: %s: control: parameters of a neighbour %u, no effect %u\n", name, shifted, blind);
    return expect(shifted > 1000 && blind > 1000, "a wrong picture diverges") && ok ? 0 : 1;
}

} // namespace shape_effect_golden
