#pragma once

#include <webgpu/webgpu.h>

#include <cstdint>
#include <span>
#include <string>
#include <vector>

#include "diag.hpp"
#include "material_table.hpp"
#include "pass_format.hpp"
#include "ribbon_types.hpp"

namespace mat {

// Ключ кэша — ПАРА (точка входа, смешивание), а не индекс материала: инстанс делит с базой и то и
// другое, поэтому семь материалов библиотеки дают три пайплайна, а не семь. Ровно это утверждение
// и есть инвариант 2 спеки #18, и счётчик `pipelines_created()` выставлен наружу, чтобы его можно
// было проверить числом, а не глазом.
struct PipelineKey {
    uint64_t entry;
    uint8_t blend;
    bool operator==(const PipelineKey&) const = default;
};

PipelineKey pipeline_key(const char* entry, uint8_t blend);

struct RibbonPipelines {
    WGPURenderPipeline over = nullptr;
    WGPURenderPipeline once = nullptr;
};

struct ShapePipelines {
    WGPURenderPipeline mesh = nullptr;
    WGPURenderPipeline field = nullptr;
    RibbonPipelines ribbon;
    RibbonPipelines segment;
};

inline constexpr uint32_t SHAPE_KINDS = 3;

struct ShapeRequest {
    const char* entry = "";
    uint8_t blend = 0;
};

std::vector<ShapeRequest> shape_requests(const Table& table);

class ShapeSet {
public:
    ShapeSet() = default;
    ShapeSet(const ShapeSet&) = delete;
    ShapeSet& operator=(const ShapeSet&) = delete;
    ~ShapeSet() { clear(); }

    bool build(WGPUDevice device, const render::PassFormat& target, std::span<const ShapeRequest> requests,
               const char* wgsl, const std::string& file, std::span<const render::RibbonBuild> ribbons);
    void clear();
    void swap(ShapeSet& other);

    bool empty() const { return entries_.empty(); }
    const ShapePipelines* find(const PipelineKey& key) const;
    uint32_t count() const { return static_cast<uint32_t>(entries_.size()); }
    uint32_t created() const;
    const std::vector<ShaderDiag>& diags() const { return diags_; }

private:
    struct Entry {
        PipelineKey key;
        ShapePipelines pipes;
    };

    std::vector<Entry> entries_;
    std::vector<ShaderDiag> diags_;
};

} // namespace mat
