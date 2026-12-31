#pragma once
#include "game_pass.hpp"
#include "gpu.hpp"

class Wave {
public:
    Wave(const GpuContext& gpu, WGPUTextureFormat format);
    Wave(const Wave&) = delete;
    Wave& operator=(const Wave&) = delete;
    ~Wave();

    void draw(const render::PassContext& context) const;

private:
    WGPUDevice device_;
    WGPURenderPipeline pipeline_ = nullptr;
    WGPUBindGroupLayout layout_ = nullptr;
};
