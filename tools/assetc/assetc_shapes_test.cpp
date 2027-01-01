#include <cstdio>
#include <string>
#include <vector>

#include "baker_guid.hpp"
#include "format.hpp"
#include "manifest_bake.hpp"
#include "platform_args.hpp"
#include "platform_fs.hpp"
#include "platform_process.hpp"
#include "recipe_read.hpp"
#include "ribbon_read.hpp"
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

void dressed(const std::string& root) {
    manifest::Bake b;
    const std::string ships = "recipe|tin|solid|808080\nscale|1|2\nshape|hull|evenodd|moss\npath|M0 0H8V8H0Z\n";
    check(bake(root, ships, "recipe|moss|solid|206020\n", b), "a file of recipes alone bakes: " + b.error);
    if (b.assets.size() != 2) return check(false, "shapes and recipes make two sections");
    framework::graphics::RecipeTable recipes;
    framework::graphics::ShapeTable shapes;
    check(b.assets[1].guid == bakers::guid_of("recipes") &&
              recipes.open(b.assets[1].payload.data(), b.assets[1].payload.size()) && recipes.count() == 2,
          "the second section is named recipes and holds both files");
    check(shapes.open(b.assets[0].payload.data(), b.assets[0].payload.size()) && recipes.index_of("moss") == 1 &&
              shapes.find("hull").row != nullptr && shapes.find("hull").row->recipe == 1,
          "a shape carries the recipe of another file");
    check(bake(root, "recipe|tin|solid|808080\n", "recipe|moss|solid|206020\n", b) && b.assets.size() == 1 &&
              b.assets[0].guid == bakers::guid_of("recipes"),
          "recipes without a shape make one section: " + b.error);
}

void lined(const std::string& root) {
    manifest::Bake b;
    const std::string ships = "scale|1|2\nshape|hull|evenodd\nstroke|cord\npath|M0 0H8V8H0Z\n";
    const std::string rocks = "recipe|cord|solid|806040\nwidth|2\nscale|1|8\nribbon|rope|cord\npath|M0 0H8V8\n";
    check(bake(root, ships, rocks, b), "a stroke and a ribbon bake: " + b.error);
    if (b.assets.size() != 3) return check(false, "shapes, ribbons and recipes make three sections");
    framework::graphics::RibbonTable t;
    check(b.assets[1].guid == bakers::guid_of("ribbons") &&
              t.open(b.assets[1].payload.data(), b.assets[1].payload.size()) && t.count() == 2,
          "the section named ribbons holds both files");
    const framework::graphics::RibbonView hull = t.find("hull"), rope = t.find("rope");
    check(hull.row != nullptr && hull.lines[0].closed == 1 && hull.row->max_scale == 2 && rope.row != nullptr &&
              rope.lines[0].closed == 0 && rope.row->max_scale == 8,
          "the stroke goes by the name of its shape");
    check(bake(root, "scale|1|2\nribbon|rope|cord\npath|M0 0H8\n", "recipe|cord|solid|806040\nwidth|2\n", b) &&
              b.assets.size() == 2,
          "a ribbon needs no shape: " + b.error);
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
    const std::string tin = "recipe|tin|solid|808080\n";
    refused(root, tin, "\n" + tin,
            "2: " + root + "/art/rocks.shape:2: recipe 'tin' is already declared in " + root + "/art/ships.shape");
    refused(root, SHIPS, tin + "scale|1|2\nshape|pebble|evenodd|zinc\npath|M0 0H8V8H0Z\n",
            "2: " + root + "/art/rocks.shape:3: shape 'pebble' names recipe 'zinc', which no .shape file declares");
    refused(root, SHIPS, tin + "edge|blunt\n",
            "2: " + root + "/art/rocks.shape:2: edge 'blunt' is not known, use soft or hard");
    const std::string rope = "scale|1|2\nribbon|hull|tin\npath|M0 0H8\n";
    refused(root, SHIPS, rope,
            "2: " + root + "/art/rocks.shape: ribbon 'hull' is already declared in " + root + "/art/ships.shape");
    refused(root, rope, tin,
            "1: " + root + "/art/ships.shape:2: ribbon 'hull' names recipe 'tin', which has no width and fills only shapes");
    refused(root, "scale|1|2\nshape|hull|evenodd\npath|M0 0H8V8H0Z\nstroke|zinc\n", tin,
            "1: " + root + "/art/ships.shape:4: the stroke of shape 'hull' names recipe 'zinc', which no .shape file declares");
    refused(root, "scale|1|2\nshape|hull|evenodd|tin\npath|M0 0H8V8H0Z\n", tin + "width|2\n",
            "1: " + root + "/art/ships.shape:2: shape 'hull' names recipe 'tin', which has a width and draws only ribbons "
            "and strokes");
    refused(root, "scale|1|2\nribbon|far|cord\npath|M0 32000H100\n", "recipe|cord|solid|808080\nwidth|0.001\n",
            "1: " + root + "/art/ships.shape:2: ribbon 'far' is thinner than a float can hold at this place");
    refused(root, SHIPS, "", "2: " + root + "/art/rocks.shape:0: the file declares no shape, ribbon or recipe");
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
    dressed(root);
    lined(root);
    refusals(root);
    for (const char* f : {"/art/ships.shape", "/art/rocks.shape", "/game.manifest"}) platform::remove_file(root + f);
    std::printf("assetc-shapes: %s - %d cases\n", failures == 0 ? "PASS" : "FAIL", cases);
    return failures == 0 ? 0 : 1;
}
