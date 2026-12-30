#include <cstdio>
#include <string>
#include <vector>

#include "baker_guid.hpp"
#include "format.hpp"
#include "manifest_bake.hpp"
#include "platform_args.hpp"
#include "platform_fs.hpp"
#include "platform_process.hpp"
#include "shape_read.hpp"

using namespace asset;

namespace {

int failures = 0;
int cases = 0;

void check(bool ok, const std::string& what) {
    ++cases;
    if (ok) return;
    std::printf("  FAIL: %s\n", what.c_str());
    ++failures;
}

const char* const MANIFEST = "shapes|ships|art/ships.shape\n"
                             "shapes|rocks|art/rocks.shape\n";
const char* const SHIPS = "scale|1|2\nshape|hull|evenodd\npath|M0 0H8V8H0Z\n";
const char* const ROCKS = "scale|1|8\nshape|pebble|nonzero\npath|M0 0H3V3H0Z\nshape|boulder|nonzero\npath|M1 1H9V9Z\n";

void write(const std::string& path, const std::string& text) {
    codec::write_file(path, std::vector<uint8_t>(text.begin(), text.end()));
}

bool bake(const std::string& root, const std::string& ships, const std::string& rocks, manifest::Bake& b) {
    write(root + "/art/ships.shape", ships);
    write(root + "/art/rocks.shape", rocks);
    write(root + "/game.manifest", MANIFEST);
    b = manifest::Bake{};
    b.manifest = root + "/game.manifest";
    b.tools = codec::Tools{"tint", root + "/no-such-basisu"};
    b.tmp = root + "/out.ktx2.tmp";
    return manifest::bake(b);
}

void baked(const std::string& root) {
    manifest::Bake b;
    check(bake(root, SHIPS, ROCKS, b), "the shapes manifest bakes: " + b.error);
    const std::vector<std::string> deps{root + "/game.manifest", root + "/art/ships.shape", root + "/art/rocks.shape"};
    check(b.deps == deps, "deps: manifest, then both shape files");
    check(b.assets.size() == 1, "two records make one section");
    if (b.assets.size() != 1) return;
    const AssetInput& a = b.assets[0];
    check(a.guid == bakers::guid_of("shapes") && a.type == AssetType::Raw && a.residency == Residency::Mmap,
          "the section is a raw mmap table named shapes");
    framework::graphics::ShapeTable t;
    check(t.open(a.payload.data(), a.payload.size()) && t.count() == 3, "three shapes from two files");
    const framework::graphics::ShapeView hull = t.find("hull");
    const framework::graphics::ShapeView boulder = t.find("boulder");
    check(hull.row != nullptr && hull.row->max_scale == 2 && boulder.row != nullptr && boulder.row->max_scale == 8,
          "each shape keeps the scales of its own file");
}

void refused(const std::string& root, const std::string& ships, const std::string& rocks, const std::string& want) {
    manifest::Bake b;
    const bool ok = bake(root, ships, rocks, b);
    check(!ok && b.error == root + "/game.manifest:" + want, "wanted '" + want + "', got: " + b.error);
}

void refusals(const std::string& root) {
    refused(root, SHIPS, SHIPS,
            "2: " + root + "/art/rocks.shape: shape 'hull' is already declared in " + root + "/art/ships.shape");
    refused(root, "scale|1|2\nshape|hull|evenodd\npath|M0 0H8V8H0\n", ROCKS,
            "1: " + root + "/art/ships.shape:3:16: the last contour is not closed with Z");
    refused(root, SHIPS, "", "2: " + root + "/art/rocks.shape:0: the file declares no shape");
}

} // namespace

int main(int argc, char** argv) {
    platform::Args utf8_argv(argc, argv);
    const std::string root = platform::exe_dir() + "/assetc_shapes_" + std::to_string(platform::process_id());
    if (!platform::ensure_dir(root) || !platform::ensure_dir(root + "/art")) {
        std::printf("assetc-shapes: cannot create %s\n", root.c_str());
        return 3;
    }
    baked(root);
    refusals(root);
    for (const char* f : {"/art/ships.shape", "/art/rocks.shape", "/game.manifest"}) platform::remove_file(root + f);
    std::printf("assetc-shapes: %s - %d cases\n", failures == 0 ? "PASS" : "FAIL", cases);
    return failures == 0 ? 0 : 1;
}
