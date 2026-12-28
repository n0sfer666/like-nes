#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "bakers.hpp"
#include "platform_args.hpp"
#include "platform_fs.hpp"
#include "platform_process.hpp"
#include "png_fixture.hpp"

using namespace asset;

namespace {

int failures = 0;

void check(bool ok, const char* what) {
    if (ok) return;
    std::printf("  FAIL: %s\n", what);
    ++failures;
}

int copy_as_basisu(int argc, char** argv) {
    std::string in, out;
    for (int i = 1; i + 1 < argc; ++i) {
        if (std::strcmp(argv[i], "-file") == 0) in = argv[i + 1];
        if (std::strcmp(argv[i], "-output_file") == 0) out = argv[i + 1];
    }
    const std::vector<uint8_t> bytes = codec::read_file(in);
    return !bytes.empty() && codec::write_file(out, bytes) ? 0 : 1;
}

std::vector<uint8_t> baked(const std::string& root, const std::vector<uint8_t>& png,
                           const std::string& basisu) {
    const std::string src = root + "/src.png";
    const std::string tmp = root + "/out.ktx2.tmp";
    codec::write_file(src, png);
    std::vector<AssetInput> out;
    const bool ok = bakers::texture(codec::Tools{"tint", basisu}, src, "t", tmp, out);
    check(codec::read_file(src) == png, "the source PNG is left alone");
    check(codec::read_file(tmp + ".premultiplied.png").empty(), "the temporary PNG is removed");
    platform::remove_file(src);
    if (!ok || out.size() != 1) return {};
    check(out[0].tex_w == 2 && out[0].tex_h == 1, "the texture keeps its size");
    return out[0].payload;
}

} // namespace

int main(int argc, char** argv) {
    platform::Args utf8_argv(argc, argv);
    if (argc > 1 && std::strcmp(argv[1], "-ktx2") == 0) return copy_as_basisu(argc, argv);
    const std::string self = platform::exe_path();
    const std::string root =
        platform::exe_dir() + "/assetc_hd_" + std::to_string(platform::process_id());
    if (self.empty() || !platform::ensure_dir(root)) {
        std::printf("assetc-hd: cannot create %s\n", root.c_str());
        return 3;
    }

    const std::vector<uint8_t> soft =
        png_fixture::encode({2, 1, 8, 6, {}, {}, {255, 0, 200, 128, 70, 80, 90, 0}});
    std::vector<uint8_t> rgba;
    uint32_t w = 0, h = 0;
    std::string why;
    check(codec::png_to_rgba8(baked(root, soft, self), rgba, w, h, why),
          "basisu receives a readable PNG");
    check(rgba == std::vector<uint8_t>{188, 0, 147, 128, 0, 0, 0, 0},
          "basisu receives color scaled by alpha");

    const std::vector<uint8_t> opaque =
        png_fixture::encode({2, 1, 8, 6, {}, {}, {1, 2, 3, 255, 4, 5, 6, 255}});
    check(baked(root, opaque, self) == opaque, "an opaque PNG reaches basisu byte for byte");
    check(baked(root, soft, root + "/no-such-basisu").empty(), "a missing basisu fails the bake");

    std::printf("assetc-hd: %s\n", failures == 0 ? "PASS" : "FAIL");
    return failures == 0 ? 0 : 1;
}
