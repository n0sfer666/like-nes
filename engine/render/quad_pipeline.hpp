#pragma once
#include <webgpu/webgpu.h>

#include "pass_format.hpp"
#include "quad_gpu.hpp"

namespace render {

WGPURenderPipeline make_quad_pipeline(WGPUDevice device, const PassFormat& target,
                                      WGPUBindGroupLayout layout, WGPUBindGroupLayout trims = nullptr);
// Формат текстур квадов под цель кадра. Тексели PNG уже в sRGB: на sRGB-цели (её предпочитает
// `surface_format`) текстура тоже sRGB — декод при чтении и кодирование при записи гасят друг друга, и
// тайл выходит тем же байтом, что в Tiled, а не светлее.
WGPUTextureFormat quad_texel_format(WGPUTextureFormat target);

} // namespace render
