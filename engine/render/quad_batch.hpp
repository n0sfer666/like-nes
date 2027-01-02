#pragma once
#include <webgpu/webgpu.h>

#include <cstdint>
#include <memory>
#include <span>
#include <vector>

#include "draw_list.hpp"
#include "pass_format.hpp"
#include "quad_types.hpp"
#include "ribbon_types.hpp"

// Квады слоёв и спрайтов из RGBA8-текстур (спека #24, В5б). Геометрия — в экранных пикселях от
// левого верхнего угла, источник — прямоугольник текселей; тексель берётся `textureLoad`, а не
// семплером: пиксельный голден сравнивается точно на Metal, lavapipe и WARP.
namespace mat {
class Cache;
}

namespace asset {
class BundleView;
}

namespace render {

class MaterialSet;
class QuadMaterials;
class QuadTrims;
struct MaterialSource;

// Квады на этой цели кодируются в sRGB при записи: цвет очистки той же цели обязан прийти линейным,
// иначе фон и тайлы окажутся на разных шкалах.
bool quad_target_srgb(WGPUTextureFormat target);

class QuadRenderer {
public:
    QuadRenderer();
    QuadRenderer(const QuadRenderer&) = delete;
    QuadRenderer& operator=(const QuadRenderer&) = delete;
    ~QuadRenderer();

    bool init(WGPUDevice device, WGPUQueue queue, const PassFormat& target, uint32_t capacity,
              RibbonBuild ribbons = RibbonBuild::Auto);
    // Номер текстуры — порядок добавления; он же `material` спрайта. Байты в sRGB, цвет уже умножен
    // на альфу: бандл хранит его таким, свои пиксели умножает `asset::premultiply_rgba8`.
    bool add_texture(const uint8_t* rgba, uint32_t w, uint32_t h);
    uint32_t texture_count() const { return static_cast<uint32_t>(textures_.size()); }
    WGPUBindGroup texture_group(uint32_t texture) const {
        return texture < textures_.size() ? textures_[texture].group : nullptr;
    }
    bool load_trims(std::span<const QuadTrim> trims);
    bool add_materials(const MaterialSource& source, MaterialSet& out);
    bool add_materials(const asset::BundleView& own, MaterialSet& out,
                       const asset::BundleView* library = nullptr);
    bool draws_shapes(DrawKind kind, uint32_t material, RibbonBuild build = RibbonBuild::Auto) const;
    bool bind_shapes(WGPURenderPassEncoder pass, DrawKind kind, uint32_t material,
                     RibbonBuild build = RibbonBuild::Auto) const;
    mat::Cache* material_cache(uint32_t material);
    const mat::Cache* material_cache(uint32_t material) const;
    bool upload(std::span<const Quad> quads, uint32_t screen_w, uint32_t screen_h,
                std::span<const QuadParams> params = {});
    // Число draw-call; прогон за пределами загруженного, с чужой текстурой или материалом
    // пропускается.
    uint32_t draw(WGPURenderPassEncoder pass, std::span<const QuadRun> runs) const;
    void shutdown();

private:
    struct Texture {
        WGPUTexture texture = nullptr;
        WGPUTextureView view = nullptr;
        WGPUBindGroup group = nullptr;
    };
    WGPUDevice device_ = nullptr;
    WGPUQueue queue_ = nullptr;
    WGPUBindGroupLayout layout_ = nullptr;
    WGPURenderPipeline pipeline_ = nullptr;
    WGPUBuffer instances_ = nullptr;
    WGPUBuffer screen_ = nullptr;
    WGPUTextureFormat texel_ = WGPUTextureFormat_RGBA8Unorm;
    uint32_t capacity_ = 0;
    uint32_t uploaded_ = 0;
    PassFormat target_;
    RibbonBuild ribbons_ = RibbonBuild::Auto;
    std::vector<Texture> textures_;
    std::unique_ptr<QuadMaterials> materials_;
    std::unique_ptr<QuadTrims> trims_;
};

} // namespace render
