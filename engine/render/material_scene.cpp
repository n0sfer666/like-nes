#include "material_scene.hpp"

#include <cmath>
#include <string_view>

#include "hash.hpp"
#include "material_textures.hpp"

namespace matgold {
namespace {

constexpr float SIDE = 64.0f;
constexpr uint32_t VARIED_SLOT = 4;
constexpr uint8_t AUX_BINDING = 1;
constexpr std::string_view NOISE_NAME = "noise_rgba";

uint8_t slot_unit(const mat::Table& t, uint32_t m, uint8_t slot) {
    for (uint32_t hops = 0; m < t.count() && hops <= t.count(); ++hops) {
        const mat::MaterialRow& r = t.row(m);
        for (uint16_t i = 0; i < r.param_count; ++i) {
            const mat::ParamRow& p = t.param(r.param_first + i);
            if (p.slot == slot) return p.unit;
        }
        if (r.base == mat::NO_BASE) break;
        m = r.base;
    }
    return 0;
}

uint64_t aux_guid(const mat::Table& t, uint32_t m) {
    const int32_t at = t.texture_at(m, AUX_BINDING);
    return at < 0 ? 0 : t.texture(static_cast<uint32_t>(at)).guid;
}

bool same_run(const mat::Table& t, uint32_t a, uint32_t b) {
    return std::string_view(t.shader(a)) == t.shader(b) && t.row(a).blend == t.row(b).blend &&
           aux_guid(t, a) == aux_guid(t, b);
}

render::Quad place(uint32_t m, uint32_t k, uint32_t cols, uint32_t w, uint32_t h) {
    const float cx = -320.0f + 640.0f * (static_cast<float>(m) + 0.5f) / static_cast<float>(cols);
    const float cy = 180.0f - 90.0f * (static_cast<float>(k) + 0.5f);
    render::Quad q;
    q.x = std::floor(static_cast<float>(w) * 0.5f + cx - SIDE * 0.5f);
    q.y = std::floor(static_cast<float>(h) * 0.5f + cy - SIDE * 0.5f);
    q.w = q.h = SIDE;
    q.tw = q.th = static_cast<float>(TEXTURE_SIDE);
    return q;
}

} // namespace

bool Scene::init(WGPUDevice device, WGPUQueue queue, uint32_t w, uint32_t h,
                 const mat::Table& table, const char* wgsl) {
    shutdown();
    if (!quads_.init(device, queue, WGPUTextureFormat_RGBA8Unorm, table.count() * PER_MATERIAL))
        return false;
    const std::vector<uint8_t> sprite = sprite_pixels();
    const std::vector<uint8_t> noise = noise_pixels();
    const render::MaterialTexture textures[] = {
        {asset::fnv1a(NOISE_NAME.data(), NOISE_NAME.size()), noise.data(), TEXTURE_SIDE,
         TEXTURE_SIDE, true}};
    if (!quads_.add_texture(sprite.data(), TEXTURE_SIDE, TEXTURE_SIDE) ||
        !quads_.add_materials(render::MaterialSource{&table, wgsl, textures}, materials_)) {
        shutdown();
        return false;
    }
    albedo_ = upload_texture(device, queue, sprite);
    albedo_view_ = wgpuTextureCreateView(albedo_, nullptr);
    first_material_ = materials_.find(table.name(table.row(0).name_off)).value_or(0);
    if (cache() == nullptr) {
        shutdown();
        return false;
    }
    build(table, w, h);
    if (!quads_.upload(items_, w, h, params_)) {
        shutdown();
        return false;
    }
    return true;
}

void Scene::build(const mat::Table& table, uint32_t w, uint32_t h) {
    const uint32_t cols = table.count();
    std::vector<bool> placed(cols, false);
    // Порядок квадов задаётся ПАЙПЛАЙНОМ, а не материалом: квады `flash_red` и `flash_gold`
    // делят точку входа с `flash`, и группировка обязана свести их в один вызов — иначе счётчик
    // гейта 5 меряет порядок обхода таблицы, а не батчинг.
    for (uint32_t lead = 0; lead < cols; ++lead) {
        if (placed[lead]) continue;
        const uint32_t first = instances();
        for (uint32_t m = lead; m < cols; ++m) {
            if (placed[m] || !same_run(table, m, lead)) continue;
            placed[m] = true;
            const bool pixels =
                slot_unit(table, m, VARIED_SLOT) == static_cast<uint8_t>(mat::Unit::Pixels);
            for (uint32_t k = 0; k < PER_MATERIAL; ++k) {
                render::QuadParams p = materials_.defaults(first_material_ + m);
                p.value[VARIED_SLOT] += (pixels ? 1.0f : 0.25f) * static_cast<float>(k);
                items_.push_back(place(m, k, cols, w, h));
                params_.push_back(p);
                item_material_.push_back(m);
            }
        }
        runs_.push_back(
            render::QuadRun{first, instances() - first, 0, first_material_ + lead, first});
    }
}

uint32_t Scene::draw(WGPURenderPassEncoder pass) const { return quads_.draw(pass, runs_); }

void Scene::shutdown() {
    quads_.shutdown();
    if (albedo_view_) wgpuTextureViewRelease(albedo_view_);
    if (albedo_) wgpuTextureRelease(albedo_);
    albedo_view_ = nullptr;
    albedo_ = nullptr;
    materials_ = render::MaterialSet{};
    first_material_ = render::NO_MATERIAL;
    items_.clear();
    params_.clear();
    item_material_.clear();
    runs_.clear();
}

} // namespace matgold
