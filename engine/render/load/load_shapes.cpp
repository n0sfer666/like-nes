#include "load_shapes.hpp"

#include <array>
#include <cmath>
#include <numbers>
#include <span>

#include "draw_runs.hpp"
#include "field_make.hpp"
#include "load_effects.hpp"
#include "load_quads.hpp"

namespace renderload {
namespace {

constexpr uint32_t LAYERS = 4, FIELD_KINDS = 4, FIELD_CELLS = 2;
constexpr float POINT_STEP = 10, MESH_RADIUS = 24;
constexpr uint32_t WARM = 0xffb060c0u, COLD = 0x4080ffc0u, EDGE = 0xffffffc0u;
constexpr std::array<render::RibbonStop, 3> TAPER = {{{0, 0.2f, WARM}, {0.5f, 1, EDGE}, {1, 0.1f, COLD}}};

int16_t layer_of(uint32_t index) { return static_cast<int16_t>(index % LAYERS); }

render::Point turned(float angle) { return {std::cos(angle), std::sin(angle)}; }

render::ShapePlace place_of(uint32_t index, uint32_t seed, const FrameView& frame) {
    const uint32_t n = mix(index + seed);
    const uint32_t x = (n + frame.tick * (1 + n % 3)) % frame.w;
    const float angle = static_cast<float>(n % 628 + frame.tick) * 0.01f;
    return {{static_cast<float>(x), static_cast<float>(mix(n) % frame.h)}, turned(angle), 1};
}

float between(uint32_t index, uint32_t seed, uint32_t low, uint32_t high) {
    return static_cast<float>(low + mix(index + seed) % (high - low + 1));
}

} // namespace

Shapes::Shapes(const ShapeCounts& room)
    : room_(room), items_(room.total()), keys_(room.total()), runs_(room.total()),
      points_(size_t{room.ribbons} * RIBBON_POINTS), ribbon_room_(room.ribbons),
      cells_(size_t{room.fields} * FIELD_CELLS), field_room_(room.fields), mesh_room_(room.meshes),
      field_params_(room.fields), mesh_params_(room.meshes), draws_(items_, keys_),
      ribbon_list_(points_, ribbon_room_), field_list_(cells_, field_room_, field_params_),
      mesh_list_(mesh_room_, mesh_params_) {}

bool Shapes::load_mesh() {
    std::vector<render::MeshVertex> vertices;
    std::vector<uint16_t> rim, fill;
    for (uint32_t i = 0; i < MESH_BORDER; ++i) {
        const float angle = static_cast<float>(i) * 2 * std::numbers::pi_v<float> / MESH_BORDER;
        const render::Point out = turned(angle);
        const render::MeshVertex border{out.x * MESH_RADIUS, out.y * MESH_RADIUS, 0, 2 * MESH_RADIUS, 0, 0};
        render::MeshVertex outer = border;
        outer.out_x = static_cast<int16_t>(out.x * render::MESH_OUT_ONE);
        outer.out_y = static_cast<int16_t>(out.y * render::MESH_OUT_ONE);
        vertices.push_back(border);
        vertices.push_back(outer);
        const auto a = static_cast<uint16_t>(2 * i);
        const auto b = static_cast<uint16_t>(2 * ((i + 1) % MESH_BORDER));
        const auto a_out = static_cast<uint16_t>(a + 1), b_out = static_cast<uint16_t>(b + 1);
        rim.insert(rim.end(), {a, a_out, b_out, a, b_out, b});
        fill.insert(fill.end(), {static_cast<uint16_t>(2 * MESH_BORDER), a, b});
    }
    vertices.push_back({0, 0, MESH_RADIUS, 2 * MESH_RADIUS, 0, 0});
    const auto rim_count = static_cast<uint32_t>(rim.size());
    rim.insert(rim.end(), fill.begin(), fill.end());
    const render::MeshPart part{0, static_cast<uint32_t>(vertices.size()), 0,
                                static_cast<uint32_t>(rim.size()), rim_count};
    return vertices.size() == MESH_VERTICES && meshes_.load(vertices, rim, {&part, 1});
}

bool Shapes::init(const GpuContext& gpu, render::QuadRenderer& quads, WGPUTextureFormat format) {
    const auto effect = add_effects(quads, {EffectUse::SpritesAndShapes, 0, 1});
    if (!effect) return false;
    effect_ = *effect;
    return ribbons_.init(gpu.device, gpu.queue, format, room_.ribbons, room_.ribbons * RIBBON_POINTS) &&
           fields_.init(gpu.device, gpu.queue, format, room_.fields, room_.fields * FIELD_CELLS) &&
           meshes_.init(gpu.device, gpu.queue, format, room_.meshes) && load_mesh();
}

bool Shapes::push_ribbon(uint32_t index, const FrameView& frame, const render::ShapeMaterial& material) {
    std::array<render::Point, RIBBON_POINTS> path;
    for (uint32_t i = 0; i < RIBBON_POINTS; ++i) {
        const float phase = static_cast<float>(i) * 0.4f + static_cast<float>(index + frame.tick) * 0.05f;
        path[i] = {(static_cast<float>(i) - RIBBON_POINTS / 2.0f) * POINT_STEP, 24 * std::sin(phase)};
    }
    render::RibbonStyle style;
    style.fill = render::paint_solid(EDGE);
    style.width = between(index, 11, 6, 14);
    style.join = index % 3 == 0 ? render::RibbonJoin::Miter : render::RibbonJoin::Round;
    style.cap = render::RibbonCap::Round;
    if (index % 2 == 0) style.profile = TAPER;
    return ribbon_list_.push(draws_, layer_of(index), path, place_of(index, 1, frame), style, material);
}

bool Shapes::push_field(uint32_t index, const FrameView& frame, const render::ShapeMaterial& material) {
    const float size = between(index, 23, 16, 48);
    std::array<render::Field, FIELD_CELLS> parts = {render::field_circle({0, 0}, size), {}};
    size_t used = 1;
    render::ShapeStyle style;
    style.fill = render::paint_gradient({-size, 0}, WARM, {size, 0}, COLD);
    switch (index / LAYERS % FIELD_KINDS) {
        case 0: break;
        case 1: parts[0] = render::field_round_rect({0, 0}, size, size * 0.6f, size * 0.2f); break;
        case 2: parts[0] = render::field_ring({0, 0}, size * 0.7f, size); break;
        default:
            parts = {render::field_circle({-size * 0.4f, 0}, size * 0.6f),
                     render::field_circle({size * 0.4f, 0}, size * 0.5f)};
            used = FIELD_CELLS;
            style.merge = size * 0.3f;
    }
    if (index % 2 == 0) {
        style.stroke = 2;
        style.stroke_rgba = EDGE;
    }
    return field_list_.push(draws_, layer_of(index), std::span(parts).first(used), place_of(index, 2, frame),
                            style, material);
}

bool Shapes::push_mesh(uint32_t index, const FrameView& frame, const render::ShapeMaterial& material) {
    render::ShapePlace place = place_of(index, 3, frame);
    place.scale = between(index, 37, 12, 36) / MESH_RADIUS;
    const render::ShapePaint fill = render::paint_gradient({0, -MESH_RADIUS}, COLD, {0, MESH_RADIUS}, WARM);
    return mesh_list_.push(draws_, layer_of(index), 0, place, fill, true, material);
}

bool Shapes::upload(const render::QuadRenderer& quads, const ShapeCounts& counts, Dressing dressing,
                    const FrameView& frame) {
    draws_.clear();
    ribbon_list_.clear();
    field_list_.clear();
    mesh_list_.clear();
    const auto material = [&](uint32_t index, uint32_t count) {
        const bool dressed = dressing == Dressing::Effect || (dressing == Dressing::Half && index < count / 2);
        return dressed ? effect_ : render::ShapeMaterial{};
    };
    bool taken = frame.w > 0 && frame.h > 0;
    for (uint32_t i = 0; taken && i < counts.ribbons; ++i) taken = push_ribbon(i, frame, material(i, counts.ribbons));
    for (uint32_t i = 0; taken && i < counts.fields; ++i) taken = push_field(i, frame, material(i, counts.fields));
    for (uint32_t i = 0; taken && i < counts.meshes; ++i) taken = push_mesh(i, frame, material(i, counts.meshes));
    if (!taken) return false;
    built_ = draws_.build(runs_);
    return ribbons_.upload(ribbon_list_, draws_, quads, frame.w, frame.h) &&
           fields_.upload(field_list_, draws_, quads, frame.w, frame.h) &&
           meshes_.upload(mesh_list_, draws_, quads, frame.w, frame.h) &&
           ribbons_.unshaded() + fields_.unshaded() + meshes_.unshaded() == 0;
}

bool Shapes::draw(WGPURenderPassEncoder pass, const render::QuadRenderer& quads) const {
    return render::draw_runs(pass, {quads, fields_, meshes_, std::span(runs_).first(built_), &ribbons_}) == built_;
}

} // namespace renderload
