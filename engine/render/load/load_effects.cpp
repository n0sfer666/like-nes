#include "load_effects.hpp"

#include <chrono>
#include <cstdio>
#include <string>
#include <vector>

#include "material_bake.hpp"
#include "material_cache.hpp"
#include "material_set.hpp"
#include "material_source.hpp"

namespace renderload {
namespace {

using Clock = std::chrono::steady_clock;

std::string shine_wgsl(const std::string& name, float salt) {
    return "fn " + name + R"((s: Sprite) -> vec4f {
    let c = sprite_color(s);
    let wave = 0.5 + 0.5 * sin((s.texel.x + s.texel.y) * 0.2 + s.p0.x + )" + std::to_string(salt) + R"();
    return vec4f(mix(c.rgb * 0.6, vec3f(c.a), wave * 0.4), c.a);
}
)";
}

float salt_of_now() {
    const auto ticks = std::chrono::system_clock::now().time_since_epoch().count();
    return static_cast<float>(ticks / 1000 % 6000000) * 1e-6f;
}

std::optional<double> time_load(const GpuContext& gpu, const EffectSet& set) {
    render::QuadRenderer quads;
    if (!quads.init(gpu.device, gpu.queue, WGPUTextureFormat_RGBA8Unorm, 1)) return std::nullopt;
    const Clock::time_point start = Clock::now();
    if (!add_effects(quads, set)) return std::nullopt;
    return std::chrono::duration<double, std::milli>(Clock::now() - start).count();
}

} // namespace

std::optional<render::ShapeMaterial> add_effects(render::QuadRenderer& quads, const EffectSet& wanted) {
    std::string text, wgsl;
    for (uint32_t i = 0; i < wanted.count; ++i) {
        const std::string name = "shine" + std::to_string(i);
        text += "material | " + name + " | fs_" + name + " | alpha" +
                (wanted.use == EffectUse::SpritesAndShapes ? " | shapes" : "") +
                "\nparam | phase | scalar | raw | 0\n";
        wgsl += shine_wgsl("fs_" + name, wanted.salt + static_cast<float>(i) * 0.001f);
    }
    std::vector<uint8_t> bytes;
    mat::BakeError error;
    if (!mat::bake_materials(text, bytes, error)) {
        std::fprintf(stderr, "[load] the effect does not bake: line %d: %s\n", error.line, error.message.c_str());
        return std::nullopt;
    }
    mat::Table table;
    if (table.load(bytes.data(), bytes.size()) != mat::LoadResult::Ok) return std::nullopt;
    render::MaterialSet set;
    if (!quads.add_materials({&table, wgsl.c_str(), {}}, set)) return std::nullopt;
    const auto found = set.find("shine0");
    if (!found) return std::nullopt;
    const mat::Cache* cache = quads.material_cache(*found);
    if (!cache || cache->fallbacks() > 0) {
        std::fprintf(stderr, "[load] this card did not accept the effect, its times would be false\n");
        return std::nullopt;
    }
    return render::ShapeMaterial{*found, set.defaults(*found)};
}

std::optional<double> time_first_effect(const GpuContext& gpu) {
    return time_load(gpu, {EffectUse::SpritesAndShapes, salt_of_now(), 1});
}

bool time_effects(const GpuContext& gpu, uint32_t rounds, EffectTimes& out) {
    const float salt = salt_of_now();
    for (uint32_t i = 0; i < rounds; ++i) {
        const float own = salt + static_cast<float>(i) * 0.02f;
        const auto sprites = time_load(gpu, {EffectUse::Sprites, own, 1});
        const auto shapes = time_load(gpu, {EffectUse::SpritesAndShapes, own + 0.005f, 1});
        const auto again = time_load(gpu, {EffectUse::SpritesAndShapes, own + 0.005f, 1});
        const auto two = time_load(gpu, {EffectUse::SpritesAndShapes, own + 0.01f, 2});
        if (!sprites || !shapes || !again || !two) return false;
        out.sprites.add(*sprites);
        out.shapes.add(*shapes);
        out.shapes_again.add(*again);
        out.next.add(*two - *shapes);
    }
    return rounds > 0;
}

} // namespace renderload
