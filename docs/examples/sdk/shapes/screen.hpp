#pragma once
#include <string_view>

#include "bundle_view.hpp"
#include "field_batch.hpp"
#include "gpu.hpp"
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
