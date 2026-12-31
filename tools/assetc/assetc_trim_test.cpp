#include <cstdio>
#include <string>
#include <vector>

#include "baker_guid.hpp"
#include "clip_read.hpp"
#include "manifest_bake.hpp"
#include "platform_args.hpp"
#include "platform_fs.hpp"
#include "platform_process.hpp"
#include "png_fixture.hpp"
#include "trim_read.hpp"

using namespace asset;
using framework::graphics::ClipTable;
using framework::graphics::ClipView;
using framework::graphics::NO_TRIM;
using framework::graphics::TrimTable;

namespace {

int failures = 0;
int cases = 0;

void check(bool ok, const std::string& what) {
    ++cases;
    if (ok) return;
    std::printf("  FAIL: %s\n", what.c_str());
    ++failures;
}

void write(const std::string& path, const std::string& text) {
    codec::write_file(path, std::vector<uint8_t>(text.begin(), text.end()));
}

std::vector<uint8_t> picture() {
    std::vector<uint8_t> rgba(64 * 32 * 4, 0);
    for (int y = 0; y < 32; ++y)
        for (int x = 0; x < 64; ++x) {
            const bool ramp = x < 32 && x <= y;
            const bool block = x >= 32;
            if (ramp || block) rgba[static_cast<std::size_t>(y * 64 + x) * 4 + 3] = 255;
        }
    return png_fixture::encode({64, 32, 8, 6, {}, {}, rgba});
}

const char* const SHEET = "image|hero.png\ngrid|32|32\nclip|walk|row=0|from=0|to=1|ticks=6|loop\n"
                          "clip|back|row=0|from=1|to=0|ticks=6|loop\n";

const char* const LYING =
    R"({"frames":[{"filename":"lying 0.ase","frame":{"x":0,"y":0,"w":16,"h":32},"rotated":true,"trimmed":false,
"spriteSourceSize":{"x":0,"y":0,"w":32,"h":16},"sourceSize":{"w":32,"h":16},"duration":100}],
"meta":{"image":"hero.png","size":{"w":64,"h":32},
"frameTags":[{"name":"turn","from":0,"to":0,"direction":"forward"}]}})";

bool bake(const std::string& root, const std::string& text, manifest::Bake& b) {
    write(root + "/game.manifest", text);
    b = manifest::Bake{};
    b.manifest = root + "/game.manifest";
    b.tools = codec::Tools{"tint", root + "/no-such-basisu"};
    b.tmp = root + "/out.ktx2.tmp";
    return manifest::bake(b);
}

const AssetInput* find(const manifest::Bake& b, const char* name) {
    for (const AssetInput& a : b.assets)
        if (a.guid == bakers::guid_of(name)) return &a;
    return nullptr;
}

void trimmed(const std::string& root) {
    manifest::Bake b;
    check(bake(root, "clips|hero|sheet|art/hero.sheet\ntexture|hero_sheet|pixel|art/hero.png|trim\n", b), b.error);
    const AssetInput* section = find(b, "trims");
    const AssetInput* clips = find(b, "clips");
    if (section == nullptr || clips == nullptr) return check(false, "the bundle carries trims and clips");
    TrimTable trims;
    ClipTable table;
    if (!trims.open(section->payload.data(), section->payload.size()) ||
        !table.open(clips->payload.data(), clips->payload.size()))
        return check(false, "both sections open");
    const uint64_t guid = bakers::guid_of("hero_sheet");
    const uint16_t ramp = trims.find(guid, 0, 0, 32, 32);
    check(trims.whole(guid, 64, 32) == 1 && ramp == 2 && trims.rows().size() == 2,
          "one mesh for the picture and one for the ramp, shared by both clips");
    check(trims.find(guid, 32, 0, 32, 32) == NO_TRIM, "a full cell gets no mesh");
    const ClipView walk = table.find("hero/walk"), back = table.find("hero/back");
    if (walk.cels.size() != 2 || back.cels.size() != 2) return check(false, "both clips have two frames");
    check(walk.cels[0].trim == ramp && walk.cels[1].trim == NO_TRIM && back.cels[0].trim == NO_TRIM &&
              back.cels[1].trim == ramp,
          "frames name the mesh of their own cell");
}

void lying(const std::string& root) {
    manifest::Bake b;
    check(bake(root, "clips|lying|aseprite|art/lying.json\ntexture|hero_sheet|pixel|art/hero.png|trim\n", b), b.error);
    const AssetInput* section = find(b, "trims");
    const AssetInput* clips = find(b, "clips");
    TrimTable trims;
    ClipTable table;
    if (section == nullptr || clips == nullptr || !trims.open(section->payload.data(), section->payload.size()) ||
        !table.open(clips->payload.data(), clips->payload.size()))
        return check(false, "the lying frame bakes with a mesh");
    const uint16_t cell = trims.find(bakers::guid_of("hero_sheet"), 0, 0, 16, 32);
    const ClipView turn = table.find("lying/turn");
    check(cell != NO_TRIM && turn.cels.size() == 1 && turn.cels[0].w == 32 && turn.cels[0].trim == cell,
          "a frame packed lying down is cut by the cell it takes in the picture");
}

void whole(const std::string& root) {
    manifest::Bake b;
    check(bake(root, "clips|hero|sheet|art/hero.sheet\ntexture|hero_sheet|pixel|art/hero.png\n", b), b.error);
    check(find(b, "trims") == nullptr, "a picture without the mark is not trimmed");
    codec::write_file(root + "/art/full.png",
                      png_fixture::encode({4, 4, 8, 6, {}, {}, std::vector<uint8_t>(4 * 4 * 4, 0xff)}));
    check(bake(root, "texture|full|pixel|art/full.png|trim\n", b) && find(b, "trims") == nullptr,
          "a picture without holes makes no section: " + b.error);
}

} // namespace

int main(int argc, char** argv) {
    platform::Args utf8_argv(argc, argv);
    const std::string root = platform::exe_dir() + "/assetc_trim_" + std::to_string(platform::process_id());
    if (!platform::ensure_dir(root) || !platform::ensure_dir(root + "/art")) {
        std::printf("assetc-trim: cannot create %s\n", root.c_str());
        return 3;
    }
    codec::write_file(root + "/art/hero.png", picture());
    write(root + "/art/hero.sheet", SHEET);
    write(root + "/art/lying.json", LYING);
    trimmed(root);
    lying(root);
    whole(root);
    for (const char* f : {"/art/hero.png", "/art/hero.sheet", "/art/lying.json", "/art/full.png", "/game.manifest"})
        platform::remove_file(root + f);
    std::printf("assetc-trim: %s - %d cases\n", failures == 0 ? "PASS" : "FAIL", cases);
    return failures == 0 ? 0 : 1;
}
