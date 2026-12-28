#pragma once

#include <webgpu/webgpu.h>

#include <cstdint>
#include <vector>

#include "material_cache.hpp"
#include "material_set.hpp"
#include "material_source.hpp"
#include "material_table.hpp"
#include "quad_batch.hpp"

// Сцена гейтов 4/5/6 спеки #18: каждый материал библиотеки нарисован НЕСКОЛЬКИМИ объектами с
// разными значениями параметров. Вопрос сцены не «красиво ли», а «сколько вышло вызовов
// отрисовки»: параметры едут в инстансном буфере, поэтому четыре объекта одного материала и семь
// материалов, делящих три точки входа, обязаны дать ТРИ вызова, а не двадцать восемь.
namespace matgold {

constexpr uint32_t PER_MATERIAL = 4;

class Scene {
public:
    // Значения параметров берутся из таблицы, а варьируемый параметр — у слота 4, который у всех
    // трёх эффектов свой (сила вспышки, толщина обводки, порог растворения).
    bool init(WGPUDevice device, WGPUQueue queue, uint32_t w, uint32_t h, const mat::Table& table,
              const char* wgsl);
    void shutdown();

    // Возвращает число вызовов отрисовки — то самое, что утверждает гейт 5.
    uint32_t draw(WGPURenderPassEncoder pass) const;

    mat::Cache* cache() { return quads_.material_cache(first_material_); }
    const mat::Cache* cache() const { return quads_.material_cache(first_material_); }
    uint32_t instances() const { return static_cast<uint32_t>(items_.size()); }

    // Проход нормалей рисует ЭТИ ЖЕ квады своим пайплайном, поэтому ему нужны и они, и
    // материал каждого из них: карту нормали выбирает материал, а порядок квадов задан
    // батчингом сцены, и вывести одно из другого делением на `PER_MATERIAL` уже нельзя.
    const std::vector<render::Quad>& items() const { return items_; }
    const std::vector<render::QuadParams>& params() const { return params_; }
    uint32_t item_material(uint32_t i) const { return item_material_[i]; }

    // Альбедо сцены: проходу нормалей оно нужно как ПОКРЫТИЕ — за кромкой спрайта нормали нет.
    WGPUTextureView albedo_view() const { return albedo_view_; }

private:
    void build(const mat::Table& table, uint32_t w, uint32_t h);

    render::QuadRenderer quads_;
    render::MaterialSet materials_;
    uint32_t first_material_ = render::NO_MATERIAL;
    WGPUTexture albedo_ = nullptr;
    WGPUTextureView albedo_view_ = nullptr;
    std::vector<render::Quad> items_;
    std::vector<render::QuadParams> params_;
    std::vector<uint32_t> item_material_;
    std::vector<render::QuadRun> runs_;
};

} // namespace matgold
