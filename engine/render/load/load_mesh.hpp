#pragma once
#include "load_gpu.hpp"

namespace renderload {

class Mesh {
public:
    static constexpr uint32_t VERTICES = 99999;

    bool init(const GpuContext& gpu, WGPUTextureFormat target);
    void draw(WGPURenderPassEncoder pass, uint32_t copies) const;

private:
    Pipeline pipeline_;
    Buffer vertices_;
};

} // namespace renderload
