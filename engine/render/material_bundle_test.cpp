#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "bundle_writer.hpp"
#include "hash.hpp"
#include "material_bake.hpp"
#include "material_bundle.hpp"

namespace {

using asset::AssetInput;

int fails = 0;

void check(bool ok, const std::string& what) {
    if (ok) return;
    std::printf("render-material-bundle: FAIL: %s\n", what.c_str());
    ++fails;
}

uint64_t guid(std::string_view name) { return asset::fnv1a(name.data(), name.size()); }

AssetInput section(std::string_view name, std::vector<uint8_t> bytes) {
    const auto size = static_cast<uint32_t>(bytes.size());
    return {guid(name), asset::AssetType::Raw, asset::Codec::Raw, asset::Residency::Mmap, std::move(bytes), size};
}

AssetInput texture(std::string_view name, uint8_t value, uint32_t flags = asset::TEXTURE_FLAG_DATA) {
    return {guid(name), asset::AssetType::Texture, asset::Codec::Raw, asset::Residency::Stream,
            {value, value, value, 255}, 4, 1, 1, asset::TEX_FORMAT_RGBA8_UNORM, flags};
}

AssetInput colour_table() {
    std::vector<uint8_t> bytes;
    mat::BakeError err;
    check(mat::bake_materials("material | c | fs_c | alpha\ntex | tone | tone_rgba | 1\n", bytes, err),
          "the colour fixture bakes: " + err.message);
    return section("materials", std::move(bytes));
}

AssetInput table() {
    std::vector<uint8_t> bytes;
    mat::BakeError err;
    check(mat::bake_materials("material | a | fs_a | alpha\ntex | noise | noise_rgba | 1 | data\n"
                              "material | b | fs_b | alpha\ntex | noise | noise_rgba | 1 | data\n"
                              "tex | normal | absent_normal | 2 | data\n",
                              bytes, err),
          "the fixture bakes: " + err.message);
    return section("materials", std::move(bytes));
}

AssetInput wgsl() { return section("effects.wgsl", {'/', '/', 0}); }

class Bundle {
public:
    explicit Bundle(std::vector<AssetInput> assets) : bytes_(asset::write_bundle(std::move(assets))) {
        static_assert(__STDCPP_DEFAULT_NEW_ALIGNMENT__ >= asset::BASE_ALIGN);
        check(view.open(bytes_.data(), bytes_.size(), false), "the fixture opens");
    }
    Bundle(const Bundle&) = delete;
    Bundle& operator=(const Bundle&) = delete;

    asset::BundleView view;

private:
    std::vector<uint8_t> bytes_;
};

void refused(const Bundle& own, const Bundle* library, const char* part) {
    render::BundleMaterials out;
    std::string error;
    const bool ok = render::read_materials(own.view, library == nullptr ? nullptr : &library->view, out, error);
    check(!ok && error.find(part) != std::string::npos, std::string("refusal says '") + part + "': " + error);
}

void found() {
    const Bundle own({table(), wgsl(), texture("noise_rgba", 7)});
    const Bundle bare({table(), wgsl()});
    const Bundle library({texture("noise_rgba", 9)});
    const Bundle colour({colour_table(), wgsl(), texture("tone_rgba", 9, 0)});
    const Bundle normals({texture("noise_rgba", 9), texture("absent_normal", 5)});
    render::BundleMaterials out;
    std::string error;
    check(render::read_materials(own.view, &library.view, out, error), "both bundles are read: " + error);
    check(out.textures.size() == 1 && out.textures[0].rgba[0] == 7, "the texture of the own bundle wins, once");
    check(out.textures.size() == 1 && out.textures[0].data, "the mark is passed on");
    check(out.table.count() == 2 && std::strcmp(out.wgsl, "//") == 0, "the table and the shader text are read");
    check(render::read_materials(bare.view, &library.view, out, error), "the library is asked: " + error);
    check(out.textures.size() == 1 && out.textures[0].rgba[0] == 9, "a missing texture comes from the library");
    check(render::read_materials(colour.view, nullptr, out, error) && !out.textures[0].data,
          "a colour texture is passed on as colour: " + error);
    check(render::read_materials(bare.view, &normals.view, out, error) && out.textures.size() == 1,
          "a texture outside the drawn slot is checked, not passed on: " + error);
}

void refusals() {
    const Bundle library({texture("noise_rgba", 9)});
    const Bundle bare({table(), wgsl()});
    AssetInput packed = texture("noise_rgba", 7);
    packed.codec = asset::Codec::Zstd;
    const Bundle faulty({table(), wgsl(), packed});
    const Bundle no_table({wgsl()});
    const Bundle no_wgsl({table()});
    const Bundle open_ended({table(), section("effects.wgsl", {'/', '/'})});
    const Bundle garbage({section("materials", std::vector<uint8_t>(64, 0x5A)), wgsl()});
    const Bundle colour_noise({texture("noise_rgba", 9, 0)});
    const Bundle colour_normal({texture("noise_rgba", 9), texture("absent_normal", 5, 0)});
    const Bundle colour_wanted({colour_table(), wgsl(), texture("tone_rgba", 9)});
    refused(bare, &colour_noise, "`a`: slot `noise` expects a data texture, the bundle has a colour one");
    refused(bare, &colour_normal, "`b`: slot `normal` expects a data texture, the bundle has a colour one");
    refused(colour_wanted, nullptr, "`c`: slot `tone` expects a colour texture, the bundle has a data one");
    refused(bare, nullptr, "`a`: slot `noise`: texture is ");
    refused(faulty, &library, "`a`: slot `noise`: texture is ");
    refused(no_table, &library, "section `materials`: ");
    refused(no_wgsl, &library, "section `effects.wgsl`: ");
    refused(open_ended, &library, "no terminating zero");
    refused(garbage, &library, "section `materials`: ");
}

} // namespace

int main() {
    found();
    refusals();
    std::printf("render-material-bundle: %s\n", fails == 0 ? "PASS" : "FAIL");
    return fails == 0 ? 0 : 1;
}
