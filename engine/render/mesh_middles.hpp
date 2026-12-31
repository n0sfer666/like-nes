#pragma once
#include <webgpu/webgpu.h>

#include <cstdint>
#include <span>
#include <vector>

#include "draw_list.hpp"
#include "mesh_types.hpp"
#include "pass_format.hpp"

namespace render {

class MeshMiddles {
public:
    MeshMiddles() = default;
    MeshMiddles(const MeshMiddles&) = delete;
    MeshMiddles& operator=(const MeshMiddles&) = delete;
    ~MeshMiddles() { shutdown(); }

    static bool fits(const PassFormat& target, uint32_t capacity, float least);
    bool init(WGPUDevice device, WGPUQueue queue, const PassFormat& target, WGPUBindGroupLayout texture,
              WGPUBindGroupLayout own, uint32_t capacity, float least);
    void load(std::span<const MeshVertex> vertices, std::span<const uint16_t> indices,
              std::span<const MeshPart> parts);
    void clear();
    void collect(std::span<MeshInstance> ordered, const DrawList& draws);
    uint32_t count() const { return static_cast<uint32_t>(order_.size()); }
    bool split(uint32_t at) const { return at < split_.size() && split_[at] != 0; }
    float z(uint32_t level) const { return 1 - static_cast<float>(level + 1) * step_; }
    uint32_t draw(WGPURenderPassEncoder pass, std::span<const MeshPart> parts, uint32_t first, uint32_t end) const;
    void shutdown();

private:
    struct Body {
        float area = 0;
        float depth = 0;
        float thick = 0;
    };

    static Body body_of(const MeshPart& part, std::span<const MeshVertex> vertices, std::span<const uint16_t> indices);
    bool solid(const MeshInstance& m) const;

    WGPUQueue queue_ = nullptr;
    WGPURenderPipeline pipeline_ = nullptr;
    WGPUBuffer copies_ = nullptr;
    std::vector<Body> bodies_;
    std::vector<uint8_t> split_;
    std::vector<uint32_t> order_;
    std::vector<MeshInstance> ordered_;
    float least_ = 0;
    float step_ = 0;
};

} // namespace render
