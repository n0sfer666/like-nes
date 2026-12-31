#include "manifest_texture.hpp"

#include "baker_guid.hpp"
#include "bakers.hpp"
#include "platform_fs.hpp"

namespace asset::manifest {
namespace {

constexpr size_t MAX_PNG_BYTES = 64u << 20;

} // namespace

bool bake_texture(Bake& b, const Record& r, const std::string& file, Textures& textures, Trims& trims) {
    std::vector<uint8_t> png;
    if (!platform::read_bytes_capped(file, png, MAX_PNG_BYTES))
        return bake_fail(b, r.line, "cannot read " + file + " (missing, unreadable or over 64 MiB)");
    std::string why;
    uint32_t w = 0, h = 0;
    if (!codec::png_info(png, w, h, why)) return bake_fail(b, r.line, file + ": " + why);
    textures[r.path] = {framework::tiled::Image{bakers::guid_of(r.name.c_str()), w, h}, r.data};
    if (r.codec == "pixel") {
        const auto use = r.data ? bakers::TextureUse::Data : bakers::TextureUse::Colour;
        if (!bakers::pixel(png, r.name.c_str(), b.assets, why, use)) return bake_fail(b, r.line, file + ": " + why);
        if (r.trim) gather_trim(r, b.assets.back(), trims);
        return true;
    }
    if (!bakers::texture(b.tools, file, r.name.c_str(), b.tmp, b.assets))
        return bake_fail(b, r.line, file + ": hd bake failed (basisu missing or it failed, see above); "
                               "pixel needs no basisu");
    return true;
}

} // namespace asset::manifest
