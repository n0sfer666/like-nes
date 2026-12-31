#pragma once
#include <webgpu/webgpu.h>

#include <cstdint>
#include <functional>

#include "draw_area.hpp"
#include "draw_list.hpp"
#include "pass_timer.hpp"

namespace render {

struct PassContext {
    WGPUCommandEncoder encoder = nullptr;
    WGPUTextureView frame = nullptr;
    WGPUTextureView target = nullptr;
    WGPUTextureFormat format = WGPUTextureFormat_Undefined;
    uint32_t width = 0, height = 0;
    DrawArea area{};
    const char* name = "";
    PassTimer* timer = nullptr;

    WGPURenderPassEncoder begin() const;
    WGPURenderPassEncoder begin(const WGPURenderPassDescriptor& desc) const;
};

struct GamePass {
    const char* name = "";
    bool reads_frame = false;
    bool writes_frame = false;
    std::function<void(const PassContext&)> draw{};
};

bool push_pass(DrawList& draws, int16_t layer, uint32_t pass);

} // namespace render
