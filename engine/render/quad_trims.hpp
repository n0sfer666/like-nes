#pragma once
#include <webgpu/webgpu.h>

#include <cstdint>
#include <span>
#include <vector>

#include "pass_format.hpp"
#include "quad_types.hpp"

namespace render {

inline constexpr uint32_t QUAD_TRIM_VERTICES = (QUAD_TRIM_POINTS - 2) * 3;

class QuadTrims {
public:
    QuadTrims() = default;
    QuadTrims(const QuadTrims&) = delete;
    QuadTrims& operator=(const QuadTrims&) = delete;
    ~QuadTrims();

    bool init(WGPUDevice device, WGPUQueue queue, const PassFormat& target, WGPUBindGroupLayout texture,
              uint32_t capacity, std::span<const QuadTrim> trims);
    void upload(std::span<const Quad> quads);
    bool covers(const QuadRun& run) const;
    void bind(WGPURenderPassEncoder pass) const;

private:
    struct Ahead {
        uint32_t next = 0;
        uint32_t foreign = 0;
        uint32_t texture = NO_TEXTURE;
    };

    WGPUBindGroupLayout layout_ = nullptr;
    WGPURenderPipeline pipeline_ = nullptr;
    WGPUBuffer trims_ = nullptr;
    WGPUBindGroup group_ = nullptr;
    std::vector<uint32_t> textures_;
    std::vector<Ahead> ahead_;
};

} // namespace render
