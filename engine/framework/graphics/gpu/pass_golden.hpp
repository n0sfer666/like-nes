#pragma once
#include <cstdint>
#include <functional>
#include <span>
#include <vector>

#include "draw_frame.hpp"
#include "gpu.hpp"
#include "middle_golden.hpp"

namespace pass_golden {

using middle_golden::Frame;
using middle_golden::Scene;
using middle_golden::SIDE;

using Record = std::function<void(WGPUCommandEncoder)>;

class Canvas {
public:
    Canvas(const GpuContext& gpu, const render::PassFormat& format, bool readable = true);
    Canvas(const Canvas&) = delete;
    Canvas& operator=(const Canvas&) = delete;
    ~Canvas();

    render::FrameTarget target() const;
    void submit(const Record& record) const;
    Frame read() const;

private:
    const GpuContext& gpu_;
    WGPUTexture color_ = nullptr;
    WGPUTexture depth_ = nullptr;
    WGPUTextureView color_view_ = nullptr;
    WGPUTextureView depth_view_ = nullptr;
};

class Invert {
public:
    Invert(const GpuContext& gpu, WGPUTextureFormat format);
    Invert(const Invert&) = delete;
    Invert& operator=(const Invert&) = delete;
    ~Invert();

    void draw(const render::PassContext& context) const;

private:
    WGPUDevice device_ = nullptr;
    WGPURenderPipeline pipeline_ = nullptr;
    WGPUBindGroupLayout layout_ = nullptr;
};

struct Shot {
    render::FrameCount count;
    Frame pixels;
};

bool expect(bool ok, const char* what);
render::FrameDraws draws_of(const Scene& scene);
bool box(Scene& scene, int16_t layer, float x, float y, float half_x, float half_y, uint32_t rgba);
Shot shoot(const Canvas& canvas, const Scene& scene, std::span<const render::GamePass> passes, render::FrameCopy& copy);

int check_layers(GpuContext& gpu, const mesh_golden::Baked& baked);
int check_context(GpuContext& gpu, const mesh_golden::Baked& baked);
int check_skips(GpuContext& gpu, const mesh_golden::Baked& baked);
int check_warm(GpuContext& gpu, const mesh_golden::Baked& baked);
int check_quiet(GpuContext& gpu, const mesh_golden::Baked& baked);
int check_stencil(GpuContext& gpu);
int check_timer(const mesh_golden::Baked& baked);

} // namespace pass_golden
