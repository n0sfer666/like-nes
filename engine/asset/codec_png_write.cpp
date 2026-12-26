#include "codec.hpp"

#define STB_IMAGE_WRITE_STATIC
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image_write.h"

namespace asset::codec {
namespace {

void append(void* out, void* data, int size) {
    const uint8_t* bytes = static_cast<const uint8_t*>(data);
    static_cast<std::vector<uint8_t>*>(out)->insert(static_cast<std::vector<uint8_t>*>(out)->end(),
                                                    bytes, bytes + size);
}

} // namespace

bool rgba8_to_png(const std::vector<uint8_t>& rgba, uint32_t w, uint32_t h, std::vector<uint8_t>& png) {
    png.clear();
    if (w == 0 || h == 0 || rgba.size() != std::size_t{4} * w * h) return false;
    return stbi_write_png_to_func(append, &png, static_cast<int>(w), static_cast<int>(h), 4,
                                  rgba.data(), static_cast<int>(w * 4)) != 0;
}

} // namespace asset::codec
