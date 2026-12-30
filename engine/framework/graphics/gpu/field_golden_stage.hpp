#pragma once
#include <cstdint>
#include <span>
#include <vector>

#include "draw_runs.hpp"
#include "gpu.hpp"

namespace field_golden {

struct Stage {
    explicit Stage(uint32_t shapes)
        : items(shapes), keys(shapes), cells(shapes), instances(shapes), runs(shapes), draws(items, keys),
          fields(cells, instances) {}

    std::vector<render::DrawItem> items;
    std::vector<uint64_t> keys;
    std::vector<render::FieldCell> cells;
    std::vector<render::ShapeInstance> instances;
    std::vector<render::DrawRun> runs;
    render::DrawList draws;
    render::FieldList fields;
    render::QuadRenderer quads;
    render::FieldRenderer renderer;
    render::MeshRenderer meshes;
    uint32_t built = 0;

    bool init(const GpuContext& gpu) {
        const uint8_t white[4] = {255, 255, 255, 255};
        const auto room = static_cast<uint32_t>(items.size());
        return quads.init(gpu.device, gpu.queue, WGPUTextureFormat_RGBA8Unorm, 16) &&
               quads.add_texture(white, 1, 1) && quads.add_texture(white, 1, 1) &&
               renderer.init(gpu.device, gpu.queue, WGPUTextureFormat_RGBA8Unorm, room, room);
    }
    void clear() {
        draws.clear();
        fields.clear();
    }
    void build() { built = draws.build(runs); }
    bool upload(uint32_t w, uint32_t h) { return renderer.upload(fields, draws, quads, w, h); }
    bool close(uint32_t w, uint32_t h) {
        build();
        return upload(w, h);
    }
    uint32_t draw(WGPURenderPassEncoder pass) const {
        return render::draw_runs(pass, quads, renderer, meshes, std::span(runs).first(built));
    }
};

} // namespace field_golden
