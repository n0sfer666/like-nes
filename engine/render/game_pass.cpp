#include "game_pass.hpp"

namespace render {

WGPURenderPassEncoder PassContext::begin() const {
    if (!target) return nullptr;
    WGPURenderPassColorAttachment color = {};
    color.view = target;
    color.loadOp = WGPULoadOp_Load;
    color.storeOp = WGPUStoreOp_Store;
    WGPURenderPassDescriptor desc = {};
    desc.colorAttachmentCount = 1;
    desc.colorAttachments = &color;
    return begin(desc);
}

WGPURenderPassEncoder PassContext::begin(const WGPURenderPassDescriptor& desc) const {
    return begin_timed_pass(encoder, desc, timer, name);
}

bool push_pass(DrawList& draws, int16_t layer, uint32_t pass) {
    return draws.push(DrawKind::Passes, layer, {.first = pass, .count = 1});
}

} // namespace render
