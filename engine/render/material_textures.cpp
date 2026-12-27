#include "material_textures.hpp"

#include <algorithm>

#include "premultiply.hpp"
#include "quad_gpu.hpp"

namespace matgold {

WGPUTexture upload_texture(WGPUDevice device, WGPUQueue queue, const std::vector<uint8_t>& px) {
    return render::make_rgba8_texture(device, queue, WGPUTextureFormat_RGBA8Unorm, px.data(),
                                      TEXTURE_SIDE, TEXTURE_SIDE);
}

std::vector<uint8_t> sprite_pixels() {
    std::vector<uint8_t> px(4u * TEXTURE_SIDE * TEXTURE_SIDE);
    for (uint32_t y = 0; y < TEXTURE_SIDE; ++y) {
        for (uint32_t x = 0; x < TEXTURE_SIDE; ++x) {
            const float dx = (static_cast<float>(x) + 0.5f) / TEXTURE_SIDE - 0.5f;
            const float dy = (static_cast<float>(y) + 0.5f) / TEXTURE_SIDE - 0.5f;
            uint8_t* p = px.data() + 4 * (y * TEXTURE_SIDE + x);
            const float cover = std::clamp((SPRITE_R2 - dx * dx - dy * dy) / 0.08f, 0.0f, 1.0f);
            const uint32_t alpha = static_cast<uint32_t>(255.0f * cover);
            p[0] = static_cast<uint8_t>(60 + 5 * x);
            p[1] = static_cast<uint8_t>(90 + 4 * y);
            p[2] = 200;
            p[3] = static_cast<uint8_t>(alpha);
        }
    }
    asset::premultiply_rgba8(px);
    return px;
}

std::vector<uint8_t> noise_pixels() {
    std::vector<uint8_t> px(4u * TEXTURE_SIDE * TEXTURE_SIDE);
    uint32_t h = 0x9e3779b9u;
    for (uint32_t i = 0; i < TEXTURE_SIDE * TEXTURE_SIDE; ++i) {
        h ^= i + 0x165667b1u + (h << 6) + (h >> 2);
        h *= 0x27d4eb2fu;
        const uint8_t v = static_cast<uint8_t>((h >> 13) & 0xffu);
        uint8_t* p = px.data() + 4 * i;
        p[0] = v; p[1] = v; p[2] = v; p[3] = 255;
    }
    return px;
}

} // namespace matgold
