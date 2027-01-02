#pragma once
#include <webgpu/webgpu.h>

#include <cstdint>
#include <memory>
#include <span>
#include <vector>

#include "draw_list.hpp"
#include "material_cache.hpp"
#include "material_rows.hpp"
#include "material_set.hpp"
#include "material_source.hpp"
#include "pass_format.hpp"
#include "ribbon_types.hpp"

namespace render {

class QuadMaterials {
public:
    QuadMaterials() = default;
    QuadMaterials(const QuadMaterials&) = delete;
    QuadMaterials& operator=(const QuadMaterials&) = delete;
    ~QuadMaterials();

    bool init(WGPUDevice device, WGPUQueue queue, const PassFormat& target, uint32_t capacity,
              RibbonBuild ribbons);
    bool add(const MaterialSource& source, MaterialSet& out);
    bool upload(std::span<const QuadParams> params);
    bool bind(WGPURenderPassEncoder pass, const QuadRun& run) const;
    WGPURenderPipeline shape_pipeline(DrawKind kind, uint32_t material, RibbonBuild build) const;
    bool bind_shapes(WGPURenderPassEncoder pass, DrawKind kind, uint32_t material,
                     RibbonBuild build = RibbonBuild::Auto) const;
    mat::Cache* cache(uint32_t material);
    const mat::Cache* cache(uint32_t material) const;

private:
    struct Aux {
        uint64_t guid = 0;
        bool data = false;
        WGPUTexture texture = nullptr;
        WGPUTextureView view = nullptr;
        WGPUBindGroup group = nullptr;
    };
    struct Set {
        ~Set();
        std::shared_ptr<const MaterialRows> rows;
        mat::Cache cache;
        std::vector<Aux> aux;
        std::vector<uint32_t> aux_of;
    };

    bool add_aux(Set& set, const MaterialTexture& source);
    bool pick_aux(Set& set, const MaterialSource& source, uint32_t row);
    Set* set_of(uint32_t material) const;

    WGPUDevice device_ = nullptr;
    WGPUQueue queue_ = nullptr;
    PassFormat target_;
    RibbonBuild ribbons_ = RibbonBuild::Auto;
    WGPUBuffer params_ = nullptr;
    uint32_t capacity_ = 0;
    uint32_t uploaded_ = 0;
    uint32_t next_ = NO_MATERIAL + 1;
    std::vector<std::unique_ptr<Set>> sets_;
};

} // namespace render
