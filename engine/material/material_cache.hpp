#pragma once

#include <webgpu/webgpu.h>

#include <cstdint>
#include <string>
#include <vector>

#include "diag.hpp"
#include "effect_module.hpp"
#include "material_table.hpp"
#include "pass_format.hpp"
#include "shape_set.hpp"

namespace mat {

// Шов «материал → пайплайн»: индекс в таблице материалов на входе, готовый пайплайн на выходе.
struct CacheDesc {
    WGPUDevice device = nullptr;
    WGPUQueue queue = nullptr;
    render::PassFormat target;
    const Table* table = nullptr;
    render::RibbonBuild ribbons = render::RibbonBuild::Auto;
    const char* wgsl = nullptr;   // функции эффектов: вершинную ступень и обёртки добавляет движок
};

class Cache {
public:
    bool init(const CacheDesc& d);
    void shutdown();

    // Пайплайн материала. NULL НЕ ВОЗВРАЩАЕТСЯ НИКОГДА: материал без точки входа или пайплайн,
    // который не собрался, отдают запасной — заметный, но живой (гейт 4 спеки #18). Чёрный экран
    // и молчание — это одно и то же событие для того, кто смотрит, а розовый квад и строка в
    // stderr называют виновника.
    WGPURenderPipeline pipeline(uint32_t material);
    WGPURenderPipeline ready(uint32_t material) const;
    const ShapePipelines* ready_shapes(uint32_t material) const;

    // Собрать пайплайны всех материалов таблицы заранее. После этого `pipelines_created()` обязан
    // перестать расти — компиляция В КАДРЕ и есть тот фриз, ради которого написан инвариант 3.
    void warm_up();

    // Горячая замена библиотеки целиком (гейт 3 спеки #18). true — набор заменён; false — НИЧЕГО
    // не изменилось, кэш рисует прежним вариантом, причина лежит в `diag` с файлом и строкой.
    // Именно так: правка шейдера делается вслепую по десять раз подряд, и вариант «сохранил с
    // опечаткой — сцена погасла» стоит дороже, чем любая экономия на промежуточном наборе.
    bool reload(const char* wgsl, const std::string& file, ShaderDiag& diag);

    WGPUBindGroupLayout aux_layout() const { return aux_layout_; }

    uint32_t pipelines_created() const { return created_; }
    uint32_t fallbacks() const { return fallbacks_; }
    uint32_t reloads() const { return reloads_; }

private:
    struct Entry {
        PipelineKey key;
        WGPURenderPipeline pipe;
    };

    bool srgb() const;
    WGPURenderPipeline build(const char* entry, uint8_t blend);
    bool build_shape_fallback();
    void warm_up_shapes();
    PipelineKey key_of(uint32_t material) const;
    WGPURenderPipeline find(const PipelineKey& k) const;

    WGPUDevice device_ = nullptr;
    render::PassFormat target_;
    render::RibbonBuild ribbons_ = render::RibbonBuild::Auto;
    const Table* table_ = nullptr;
    std::string wgsl_;   // текст в собственности: кэш переживает его источник
    WGPUShaderModule module_ = nullptr;
    WGPUShaderModule fallback_module_ = nullptr;
    WGPUBindGroupLayout aux_layout_ = nullptr;
    WGPUPipelineLayout layout_ = nullptr;
    WGPURenderPipeline fallback_ = nullptr;
    std::vector<Entry> entries_;
    ShapeSet shapes_;
    ShapeSet shape_fallback_;
    uint32_t created_ = 0;
    uint32_t fallbacks_ = 0;
    uint32_t reloads_ = 0;
};

} // namespace mat
