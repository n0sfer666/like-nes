#include <cstdint>
#include <cstdio>
#include <string>
#include <utility>
#include <vector>

#include "baker_guid.hpp"
#include "bundle_writer.hpp"
#include "codec.hpp"
#include "format.hpp"
#include "material_bake.hpp"
#include "library_textures.hpp"
#include "platform_args.hpp"
#include "platform_fs.hpp"
#include "platform_process.hpp"
#include "png_fixture.hpp"

using namespace asset;

namespace {

int failures = 0;

void check(bool ok, const std::string& what) {
    if (ok) return;
    std::printf("  FAIL: %s\n", what.c_str());
    ++failures;
}

bool has(const std::string& s, const char* part) { return s.find(part) != std::string::npos; }

AssetInput materials() {
    std::vector<uint8_t> bytes;
    mat::BakeError err;
    check(mat::bake_materials("material | burn | fs_burn | alpha\n"
                              "tex | noise | noise_rgba | 1 | data\n"
                              "tex | tone | tone_rgba | 2\n",
                              bytes, err),
          "the fixture bakes: " + err.message);
    const auto size = static_cast<uint32_t>(bytes.size());
    return {bakers::guid_of("materials"), AssetType::Raw, Codec::Raw, Residency::Mmap, std::move(bytes), size};
}

bool textures(const std::string& root, const std::string& text, std::vector<AssetInput>& out,
              std::vector<std::string>& deps, std::string& error) {
    codec::write_file(root + "/t.manifest", std::vector<uint8_t>(text.begin(), text.end()));
    return bakers::material_textures(root + "/t.manifest", root + "/t.tmp", out, deps, error);
}

bool textures(const std::string& root, const std::string& text, std::vector<AssetInput>& out, std::string& error) {
    std::vector<std::string> deps;
    return textures(root, text, out, deps, error);
}

void dependencies(const std::string& root) {
    std::vector<AssetInput> assets{materials()};
    std::vector<std::string> deps{"kept"};
    std::string error;
    check(textures(root, "texture|noise_rgba|pixel|a.png|data\n", assets, deps, error) && deps.size() == 3 &&
              deps[0] == "kept" && deps[1].ends_with("t.manifest") && deps[2].ends_with("a.png"),
          "the manifest and its picture are added to the dependencies: " + error);
    check(!textures(root, "texture|noise_rgba|pixel|gone.png\n", assets, deps, error) && deps.size() == 3,
          "a refused manifest adds no dependencies");
}

void fits(const std::string& root) {
    std::vector<AssetInput> assets{materials()};
    std::string error;
    check(bakers::check_material_textures(assets, error), "textures given by the caller are not an error: " + error);
    check(textures(root, "texture|noise_rgba|pixel|a.png|data\ntexture|tone_rgba|pixel|a.png\n", assets, error) &&
              assets.size() == 3 && bakers::check_material_textures(assets, error),
          "marked and unmarked textures fit their slots: " + error);
    assets[1].codec = Codec::Ktx2Uastc;
    check(!bakers::check_material_textures(assets, error) && has(error, "material `burn`, slot `noise`: ") &&
              has(error, "codec hd"),
          "a compressed texture is refused: " + error);
}

void mismatched(const std::string& root, const char* text, const char* slot, const char* part) {
    std::vector<AssetInput> assets{materials()};
    std::string error;
    check(textures(root, text, assets, error), "the manifest bakes: " + error);
    check(!bakers::check_material_textures(assets, error) && has(error, slot) && has(error, part),
          std::string("refusal says '") + part + "': " + error);
}

void manifests(const std::string& root) {
    std::vector<AssetInput> assets{materials()};
    std::string error;
    check(!textures(root, "texture|materials|pixel|a.png\n", assets, error) && has(error, "reserved for a section"),
          "a texture cannot take the name of a section: " + error);
    const std::string credits = "credit | a | b | c | d\n";
    codec::write_file(root + "/words.txt", std::vector<uint8_t>(credits.begin(), credits.end()));
    check(!textures(root, "credits|c|words.txt\n", assets, error) && has(error, "takes texture records only"),
          "a record of another kind is refused: " + error);
    check(!textures(root, "texture|n|pixel|gone.png\n", assets, error) && has(error, "gone.png"),
          "a missing file is named: " + error);
    check(assets.size() == 1, "a refused manifest adds nothing");
    std::vector<AssetInput> broken{materials()};
    broken[0].payload.resize(8);
    check(!bakers::check_material_textures(broken, error) && has(error, "does not load"),
          "a broken table is refused: " + error);
    platform::remove_file(root + "/words.txt");
}

} // namespace

int main(int argc, char** argv) {
    platform::Args utf8_argv(argc, argv);
    const std::string root =
        platform::exe_dir() + "/assetc_materials_" + std::to_string(platform::process_id());
    if (!platform::ensure_dir(root)) {
        std::printf("assetc-materials: cannot create %s\n", root.c_str());
        return 3;
    }
    codec::write_file(root + "/a.png", png_fixture::encode({1, 1, 8, 6, {}, {}, {200, 100, 50, 128}}));
    fits(root);
    dependencies(root);
    mismatched(root, "texture|noise_rgba|pixel|a.png\n", "material `burn`, slot `noise`: ",
               "expects a data texture, the manifest has a colour one");
    mismatched(root, "texture|tone_rgba|pixel|a.png|data\n", "material `burn`, slot `tone`: ",
               "expects a colour texture, the manifest has a data one");
    manifests(root);
    platform::remove_file(root + "/a.png");
    platform::remove_file(root + "/t.manifest");
    std::printf("assetc-materials: %s\n", failures == 0 ? "PASS" : "FAIL");
    return failures == 0 ? 0 : 1;
}
