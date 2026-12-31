#pragma once
#include <cstdint>
#include <span>
#include <vector>

#include "draw_runs.hpp"
#include "field_golden.hpp"
#include "gpu.hpp"
#include "mesh_golden.hpp"
#include "shape_meshes.hpp"

namespace mesh_golden {

struct Stage {
    explicit Stage(uint32_t room, uint32_t field_room = 8)
        : items(room), keys(room), instances(room), mesh_params(room), runs(room), cells(field_room),
          field_shapes(field_room), field_params(field_room), draws(items, keys), meshes(instances, mesh_params),
          fields(cells, field_shapes, field_params) {}

    std::vector<render::DrawItem> items;
    std::vector<uint64_t> keys;
    std::vector<render::MeshInstance> instances;
    std::vector<render::QuadParams> mesh_params;
    std::vector<render::DrawRun> runs;
    std::vector<render::FieldCell> cells;
    std::vector<render::ShapeInstance> field_shapes;
    std::vector<render::QuadParams> field_params;
    render::DrawList draws;
    render::MeshList meshes;
    render::FieldList fields;
    render::QuadRenderer quads;
    render::FieldRenderer field_renderer;
    render::MeshRenderer renderer;
    uint32_t built = 0;

    bool init(const GpuContext& gpu, const Baked& baked, const render::PassFormat& format = {},
              float least_middle = 0) {
        const std::vector<uint8_t> image = field_golden::texels();
        const auto room = static_cast<uint32_t>(items.size());
        return quads.init(gpu.device, gpu.queue, format, 16) &&
               quads.add_texture(image.data(), field_golden::TEX, field_golden::TEX) &&
               field_renderer.init(gpu.device, gpu.queue, format, static_cast<uint32_t>(field_shapes.size()),
                                   static_cast<uint32_t>(cells.size())) &&
               renderer.init(gpu.device, gpu.queue, format, room, least_middle) &&
               framework::graphics::load_shapes(renderer, baked.table);
    }
    void clear() {
        draws.clear();
        meshes.clear();
        fields.clear();
    }
    void build() { built = draws.build(runs); }
    bool upload(uint32_t w, uint32_t h) {
        return field_renderer.upload(fields, draws, quads, w, h) && renderer.upload(meshes, draws, quads, w, h);
    }
    bool close(uint32_t w, uint32_t h) {
        build();
        return upload(w, h);
    }
    uint32_t draw(WGPURenderPassEncoder pass) const {
        return render::draw_runs(pass, quads, field_renderer, renderer, std::span(runs).first(built));
    }
};

} // namespace mesh_golden
