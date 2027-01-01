#include "screen.hpp"

#include <cstdio>
#include <string>

#include "platform_fs.hpp"
#include "scene.hpp"
#include "shape_meshes.hpp"

bool Bundle::open(const char* name) {
    return file.open(platform::exe_dir() + "/" + name) && view.open(file.data(), file.size(), false);
}

Screen::~Screen() {
    meshes.shutdown();
    fields.shutdown();
    quads.shutdown();
}

bool Screen::start(const GpuContext& gpu, const render::PassFormat& format) {
    // docs:begin(start)
    return quads.init(gpu.device, gpu.queue, format, 1) &&
           fields.init(gpu.device, gpu.queue, format, MAX_SHAPES, MAX_FIELDS) &&
           meshes.init(gpu.device, gpu.queue, format, MAX_MESHES);
    // docs:end(start)
}

bool Screen::load() {
    // docs:begin(load)
    framework::graphics::RecipeTable table;
    if (!bundle.open("shapes.bundle")) return false;
    if (!bundle.table("shapes", shapes) || !bundle.table("recipes", table)) return false;
    if (!framework::graphics::load_shapes(meshes, shapes)) return false;
    std::string error;
    if (!recipes.load(table, {.textures = {}, .materials = {}, .shapes = &shapes}, error)) {
        std::printf("%s\n", error.c_str());
        return false;
    }
    // docs:end(load)
    return true;
}
