#include "load_scene.hpp"

#include <cstdio>
#include <string>

#include "light_bake.hpp"
#include "shaders.hpp"

namespace renderload {
namespace {

constexpr WGPUTextureFormat FRAME_FORMAT = WGPUTextureFormat_RGBA8Unorm;
constexpr uint32_t FAR_BLUR_DIVISOR = 2, GLOW_BLUR_DIVISOR = 4;

struct PointLight {
    const char* name;
    const char* pos;
    const char* color;
};
constexpr std::array<PointLight, 5> LIGHTS = {{{"warm", "-0.42, 0.28", "1.0, 0.42, 0.28"},
                                               {"cold", "0.44, 0.50", "0.30, 0.55, 1.0"},
                                               {"moss", "0.06, -0.46", "0.45, 1.0, 0.55"},
                                               {"lamp", "-0.70, -0.30", "1.0, 0.85, 0.5"},
                                               {"dusk", "0.72, -0.20", "0.7, 0.4, 1.0"}}};

std::string light_text() {
    std::string text = "ambient | 0.40, 0.44, 0.55 | 0.6\n";
    for (const PointLight& l : LIGHTS)
        text += std::string("light | ") + l.name + " | point\nset | pos | " + l.pos +
                "\nset | height | 0.3\nset | color | " + l.color +
                "\nset | intensity | 2.0\nset | radius | 1.2\nset | shadow | 0.05\n";
    return text;
}

} // namespace

bool Scene::init_light(const GpuContext& gpu) {
    std::vector<uint8_t> bytes;
    light::BakeError err;
    if (!light::bake_lights(light_text(), bytes, err)) {
        std::fprintf(stderr, "[load] lights do not bake: line %d: %s\n", err.line,
                     err.message.c_str());
        return false;
    }
    light::Table table;
    if (table.load(bytes.data(), bytes.size()) != light::LoadResult::Ok) return false;
    const float aspect = static_cast<float>(w_) / static_cast<float>(h_);
    return light_.init(gpu.device, gpu.queue, table, FRAME_FORMAT, aspect);
}

bool Scene::init(const GpuContext& gpu, uint32_t w, uint32_t h, SceneContent content) {
    w_ = w;
    h_ = h;
    if (!quads_.init(gpu.device, gpu.queue, FRAME_FORMAT, SCENE_QUADS)) return false;
    if (!add_scene_textures(quads_) || !init_light(gpu)) return false;
    if (content == SceneContent::WithShapes) {
        shapes_ = std::make_unique<Shapes>(SCENE_SHAPES);
        if (!shapes_->init(gpu, quads_, FRAME_FORMAT)) return false;
    }
    for (Target* t : {&far_, &near_, &lit_, &output_}) {
        *t = make_target(gpu.device, w, h, FRAME_FORMAT);
        if (!*t) return false;
    }
    if (!far_blur_.init(gpu, far_.view.get(), w / FAR_BLUR_DIVISOR, h / FAR_BLUR_DIVISOR) ||
        !glow_blur_.init(gpu, lit_.view.get(), w / GLOW_BLUR_DIVISOR, h / GLOW_BLUR_DIVISOR))
        return false;
    if (!copy_.init(gpu, copy_fs_wgsl(), 1, 0, FRAME_FORMAT) ||
        !composite_.init(gpu, tonemap_fs_wgsl(), 2, 0, FRAME_FORMAT))
        return false;
    const WGPUTextureView blurred[] = {far_blur_.output()};
    const WGPUTextureView layers[] = {lit_.view.get(), glow_blur_.output()};
    far_group_ = copy_.bind(blurred, nullptr);
    composite_group_ = composite_.bind(layers, nullptr);
    return far_group_ && composite_group_;
}

bool Scene::draw(WGPUCommandEncoder enc, PassTimer& timer, uint32_t tick) {
    const SceneQuads scene = build_scene_quads(w_, h_, tick);
    if (!quads_.upload(scene.quads, w_, h_)) return false;
    if (shapes_ && !shapes_->upload(quads_, SCENE_SHAPES, Dressing::Half, {w_, h_, tick})) return false;
    size_t drawn = 0;
    bool shapes_drawn = true;
    render_pass(enc, far_.view.get(), timer.stamp(), [&](WGPURenderPassEncoder pass) {
        drawn += quads_.draw(pass, scene.far_runs);
    });
    far_blur_.draw(enc, timer);
    render_pass(enc, near_.view.get(), timer.stamp(), [&](WGPURenderPassEncoder pass) {
        copy_.draw(pass, far_group_.get());
        drawn += quads_.draw(pass, scene.near_runs);
        if (shapes_) shapes_drawn = shapes_->draw(pass, quads_);
    });
    light_.run(enc, lit_.view.get(), near_.view.get(), nullptr, nullptr, timer.stamp());
    glow_blur_.draw(enc, timer);
    render_pass(enc, output_.view.get(), timer.stamp(), [&](WGPURenderPassEncoder pass) {
        composite_.draw(pass, composite_group_.get());
    });
    return shapes_drawn && drawn == scene.far_runs.size() + scene.near_runs.size();
}

} // namespace renderload
