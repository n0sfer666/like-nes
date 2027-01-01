#pragma once
#include <cstddef>
#include <cstdint>
#include <string_view>

#include "bundle_lookup.hpp"
#include "field_batch.hpp"
#include "gpu.hpp"
#include "hash.hpp"
#include "mesh_batch.hpp"
#include "platform_io.hpp"
#include "quad_batch.hpp"
#include "recipe_book.hpp"

struct Bundle {
    platform::MappedFile file;
    asset::BundleView view;

    bool open(const char* name);

    template <typename Table>
    bool table(std::string_view name, Table& out) const;
};

template <typename Table>
bool Bundle::table(std::string_view name, Table& out) const {
    const uint8_t* data = nullptr;
    std::size_t size = 0;
    return asset::raw_table(view, asset::fnv1a(name.data(), name.size()), data, size) == asset::LookupFault::Ok &&
           out.open(data, size);
}

struct Screen {
    Bundle bundle;
    framework::graphics::ShapeTable shapes;
    framework::graphics::RecipeBook recipes;
    render::QuadRenderer quads;
    render::FieldRenderer fields;
    render::MeshRenderer meshes;

    ~Screen();
    bool start(const GpuContext& gpu, const render::PassFormat& format);
    bool load();
};
