#include "load_blur.hpp"

#include "renderer_internal.hpp"
#include "shaders.hpp"

namespace renderload {

bool Blur::init(const GpuContext& gpu, WGPUTextureView source, uint32_t w, uint32_t h) {
    constexpr WGPUTextureFormat FORMAT = WGPUTextureFormat_RGBA16Float;
    if (!pass_.init(gpu, blur_fs_wgsl(), 1, sizeof(BlurUniform), FORMAT)) return false;
    horizontal_ = make_target(gpu.device, w, h, FORMAT);
    vertical_ = make_target(gpu.device, w, h, FORMAT);
    if (!horizontal_ || !vertical_) return false;

    BlurUniform x = {}, y = {};
    x.dir[0] = 1.0f / static_cast<float>(w);
    y.dir[1] = 1.0f / static_cast<float>(h);
    step_x_ = make_filled_buffer(gpu, WGPUBufferUsage_Uniform, &x, sizeof(x));
    step_y_ = make_filled_buffer(gpu, WGPUBufferUsage_Uniform, &y, sizeof(y));
    if (!step_x_ || !step_y_) return false;

    const WGPUTextureView first[] = {source};
    const WGPUTextureView second[] = {horizontal_.view.get()};
    from_source_ = pass_.bind(first, step_x_.get());
    from_horizontal_ = pass_.bind(second, step_y_.get());
    return from_source_ && from_horizontal_;
}

void Blur::draw(WGPUCommandEncoder enc, PassTimer& timer) const {
    render_pass(enc, horizontal_.view.get(), timer.stamp(),
                [this](WGPURenderPassEncoder p) { pass_.draw(p, from_source_.get()); });
    render_pass(enc, vertical_.view.get(), timer.stamp(),
                [this](WGPURenderPassEncoder p) { pass_.draw(p, from_horizontal_.get()); });
}

} // namespace renderload
