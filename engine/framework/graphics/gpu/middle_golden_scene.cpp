#include <array>
#include <cmath>
#include <iterator>
#include <random>

#include "field_make.hpp"
#include "middle_golden.hpp"
#include "shape_effect_golden.hpp"

namespace middle_golden {
namespace {

constexpr const char* SHAPES[] = {
    "box", "star", "ring", "leaf", "cross", "bar", "frame", "wedge", "bottle", "channel"};

class Dice {
public:
    explicit Dice(uint32_t seed) : bits_(seed) {}
    uint32_t upto(uint32_t n) { return static_cast<uint32_t>(bits_() % n); }
    float between(float a, float b) { return a + (b - a) * static_cast<float>(upto(4097)) / 4096; }
    uint32_t colour(uint32_t alpha) { return (static_cast<uint32_t>(bits_()) & 0xffffff00u) | alpha; }

private:
    std::mt19937 bits_;
};

render::ShapePaint paint(Dice& dice) {
    const uint32_t weak = 40 + dice.upto(215);
    switch (dice.upto(7)) {
        case 0: return render::paint_solid(dice.colour(weak));
        case 1: return render::paint_gradient({-16, 0}, dice.colour(255), {16, 0}, dice.colour(255));
        case 2: return render::paint_gradient({-16, 0}, dice.colour(255), {16, 0}, dice.colour(weak));
        case 3: return render::paint_texture(0, -16, -10, 32, 20, 0, 0, field_golden::TEX, field_golden::TEX);
        default: return render::paint_solid(dice.colour(255));
    }
}

} // namespace

std::unique_ptr<Scene> open(const GpuContext& gpu, const mesh_golden::Baked& baked, const render::PassFormat& target,
                            float least_middle) {
    auto scene = std::make_unique<Scene>();
    render::QuadTrim whole;
    whole.texture[0] = 0;
    whole.cell[2] = whole.cell[3] = field_golden::TEX;
    for (uint32_t i = 0; i < std::size(whole.points); ++i) {
        whole.points[i][0] = i % 2 == 0 ? 0.0f : static_cast<float>(field_golden::TEX);
        whole.points[i][1] = i < 2 ? 0.0f : static_cast<float>(field_golden::TEX);
    }
    if (!shape_effect_golden::open(scene->stage, gpu, baked, scene->set, target, least_middle) ||
        !scene->stage.quads.load_trims({&whole, 1}))
        return nullptr;
    return scene;
}

bool fill(Scene& scene, const mesh_golden::Baked& baked, uint32_t seed) {
    mesh_golden::Stage& s = scene.stage;
    const std::array effects = {shape_effect_golden::use(scene.set, "keep"), shape_effect_golden::use(scene.set, "dye_red"),
                                shape_effect_golden::use(scene.set, "glow")};
    const uint32_t flat = shape_effect_golden::use(scene.set, "flat").material;
    Dice dice(seed);
    std::vector<render::Quad> quads;
    bool ok = true;
    s.clear();
    for (uint32_t i = 0; i < ITEMS; ++i) {
        const auto layer = static_cast<int16_t>(dice.upto(5));
        const float turn = dice.between(0, 6.28f);
        const render::ShapePlace place{{dice.between(0, SIDE), dice.between(0, SIDE)},
                                       {std::cos(turn), std::sin(turn)},
                                       dice.upto(4) == 0 ? dice.between(0.05f, 0.4f) : dice.between(0.5f, 3)};
        const uint32_t kind = dice.upto(10);
        if (kind == 0 && quads.size() < QUADS) {
            const auto at = static_cast<uint32_t>(quads.size());
            const float side = dice.between(8, 70);
            quads.push_back({.x = place.at.x, .y = place.at.y, .w = side, .h = side, .tw = field_golden::TEX,
                             .th = field_golden::TEX, .rgba = dice.colour(dice.upto(2) == 0 ? 255 : 120),
                             .trim = static_cast<uint16_t>(at % 2)});
            ok = s.draws.push(render::DrawKind::Quads, layer, {at, 1, 0, at % 4 == 0 ? flat : render::NO_MATERIAL}) && ok;
        } else if (kind <= 2 && s.fields.cells().size() < FIELDS) {
            const render::ShapeStyle style{.fill = paint(dice)};
            const render::ShapeMaterial effect = dice.upto(4) == 0 ? effects[dice.upto(3)] : render::ShapeMaterial{};
            ok = s.fields.push(s.draws, layer, render::field_circle({}, 14), place, style, effect) && ok;
        } else {
            const uint32_t mesh = baked.table.index_of(SHAPES[dice.upto(std::size(SHAPES))]);
            const render::ShapeMaterial effect = dice.upto(8) == 0 ? effects[dice.upto(3)] : render::ShapeMaterial{};
            ok = s.meshes.push(s.draws, layer, mesh, place, paint(dice), dice.upto(5) != 0, effect) && ok;
        }
    }
    const render::QuadParams params = scene.set.defaults(flat);
    return ok && s.quads.upload(quads, SIDE, SIDE, {&params, 1}) && s.close(SIDE, SIDE);
}

} // namespace middle_golden
