#pragma once

#include <string>
#include <utility>
#include <vector>

#include "clip_bake.hpp"
#include "tiled_import.hpp"

namespace clip_fixture {

class FakeSource : public framework::tiled::Source {
public:
    std::vector<std::pair<std::string, framework::tiled::Image>> images;

    bool tileset(const std::string&, const std::string& rel, std::string&, std::vector<uint8_t>&,
                 std::string& error) override {
        error = "no tileset '" + rel + "'";
        return false;
    }

    bool image(const std::string&, const std::string& rel, framework::tiled::Image& out, std::string& error) override {
        for (const auto& [name, image] : images)
            if (name == rel) {
                out = image;
                return true;
            }
        error = "image '" + rel + "' is not a texture record";
        return false;
    }
};

inline std::vector<framework::graphics::ClipSrc> clips() {
    using namespace framework::graphics;
    ClipSrc run;
    run.name = "hero/run";
    run.flags = CLIP_LOOP;
    run.texture_guid = 0xA1;
    run.frames = {
        ClipFrameSrc{0, 0, 16, 24, 8, 24, 3, "step",
                     {ClipBoxSrc{"push", {-4, -20, 8, 20}}, ClipBoxSrc{"hurt-head", {-6, -24, 12, 8}},
                      ClipBoxSrc{"hurt-body", {-6, -16, 12, 16}}}},
        ClipFrameSrc{16, 0, 16, 24, 8, 24, 4, "", {}},
        ClipFrameSrc{32, 0, 16, 24, 8, 24, 3, "step", {ClipBoxSrc{"attack", {2, -18, 10, 6}}}},
    };
    ClipSrc jab;
    jab.name = "hero/jab";
    jab.flags = CLIP_PINGPONG;
    jab.texture_guid = 0xB2;
    jab.frames = {
        ClipFrameSrc{0, 24, 20, 24, 10, 24, 2, "swing", {}},
        ClipFrameSrc{20, 24, 20, 24, -3, 30, 5, "", {ClipBoxSrc{"attack-wide", {4, -16, 12, 4}}}},
    };
    return {run, jab};
}

inline FakeSource source() {
    FakeSource s;
    s.images = {{"brawler.png", {0xB1, 128, 32}}, {"trim.png", {0x7A, 32, 20}}, {"rotated.png", {0x52, 2, 3}}};
    return s;
}

inline const std::string BRAWLER_JSON = R"({ "frames": [
  { "filename": "brawler 0.aseprite", "frame": { "x": 0, "y": 0, "w": 32, "h": 32 }, "rotated": false,
    "trimmed": false, "spriteSourceSize": { "x": 0, "y": 0, "w": 32, "h": 32 },
    "sourceSize": { "w": 32, "h": 32 }, "duration": 100 },
  { "filename": "brawler 1.aseprite", "frame": { "x": 32, "y": 0, "w": 32, "h": 32 }, "rotated": false,
    "trimmed": false, "spriteSourceSize": { "x": 0, "y": 0, "w": 32, "h": 32 },
    "sourceSize": { "w": 32, "h": 32 }, "duration": 100 },
  { "filename": "brawler 2.aseprite", "frame": { "x": 64, "y": 0, "w": 32, "h": 32 }, "rotated": false,
    "trimmed": false, "spriteSourceSize": { "x": 0, "y": 0, "w": 32, "h": 32 },
    "sourceSize": { "w": 32, "h": 32 }, "duration": 100 },
  { "filename": "brawler 3.aseprite", "frame": { "x": 96, "y": 0, "w": 32, "h": 32 }, "rotated": false,
    "trimmed": false, "spriteSourceSize": { "x": 0, "y": 0, "w": 32, "h": 32 },
    "sourceSize": { "w": 32, "h": 32 }, "duration": 100 }
 ],
 "meta": { "app": "https://www.aseprite.org/", "version": "1.3.7-x64",
  "image": "C:\\art\\brawler.png", "format": "RGBA8888", "size": { "w": 128, "h": 32 }, "scale": "1",
  "frameTags": [
   { "name": "idle", "from": 0, "to": 1, "direction": "forward", "color": "#000000ff" },
   { "name": "punch", "from": 1, "to": 3, "direction": "forward", "repeat": "1", "color": "#000000ff",
     "data": "1:swing" },
   { "name": "back", "from": 0, "to": 2, "direction": "reverse", "color": "#000000ff" },
   { "name": "bob", "from": 0, "to": 3, "direction": "pingpong", "color": "#000000ff" },
   { "name": "bobr", "from": 0, "to": 3, "direction": "pingpong_reverse", "repeat": "1", "color": "#000000ff",
     "data": " 0 : step " }
  ],
  "layers": [ { "name": "body", "opacity": 255, "blendMode": "normal" } ],
  "slices": [
   { "name": "hurt-body", "color": "#0000ffff", "keys": [
     { "frame": 0, "bounds": { "x": 8, "y": 4, "w": 16, "h": 28 } },
     { "frame": 2, "bounds": { "x": 0, "y": 0, "w": 0, "h": 0 } },
     { "frame": 3, "bounds": { "x": 10, "y": 4, "w": 16, "h": 28 } } ] },
   { "name": "strike", "color": "#ff0000ff", "keys": [
     { "frame": 2, "bounds": { "x": 16, "y": 8, "w": 16, "h": 8 } },
     { "frame": 3, "bounds": { "x": 0, "y": 0, "w": 0, "h": 0 } } ] }
  ]
 }
})";

inline const std::string BRAWLER_SHEET = R"(# the brawler of BRAWLER_JSON, cell by cell
image|brawler.png
grid|32|32
clip|idle|row=0|from=0|to=1|ticks=6|loop
box|idle|0|hurt-body|-8|-28|16|28
box|idle|1|hurt-body|-8|-28|16|28
clip|punch|row=0|from=1|to=3|ticks=6
box|punch|1|strike|0|-24|16|8
box|punch|2|hurt-body|-6|-28|16|28
event|punch|1|swing
clip|back|row=0|from=2|to=0|ticks=6|loop
box|back|0|strike|0|-24|16|8
box|back|1|hurt-body|-8|-28|16|28
box|back|2|hurt-body|-8|-28|16|28
clip|bob|row=0|from=0|to=3|ticks=6|loop|pingpong
box|bob|0|hurt-body|-8|-28|16|28
box|bob|1|hurt-body|-8|-28|16|28
box|bob|2|strike|0|-24|16|8
box|bob|3|hurt-body|-6|-28|16|28
clip|bobr|row=0|from=3|to=0|ticks=6
box|bobr|0|hurt-body|-6|-28|16|28
box|bobr|1|strike|0|-24|16|8
box|bobr|2|hurt-body|-8|-28|16|28
box|bobr|3|hurt-body|-8|-28|16|28
event|bobr|3|step
)";

inline const std::string TRIM_JSON = R"({ "frames": {
  "trim 0.ase": { "frame": { "x": 0, "y": 0, "w": 10, "h": 12 }, "rotated": false, "trimmed": true,
    "spriteSourceSize": { "x": 3, "y": 8, "w": 10, "h": 12 }, "sourceSize": { "w": 16, "h": 20 },
    "duration": 100 },
  "trim 1.ase": { "frame": { "x": 16, "y": 0, "w": 16, "h": 20 }, "rotated": false, "trimmed": false,
    "spriteSourceSize": { "x": 0, "y": 0, "w": 16, "h": 20 }, "sourceSize": { "w": 16, "h": 20 },
    "duration": 250 }
 },
 "meta": { "image": "trim.png", "size": { "w": 32, "h": 20 },
  "frameTags": [ { "name": "t", "from": 0, "to": 1, "direction": "forward" },
                 { "name": "late", "from": 1, "to": 1, "direction": "forward" } ],
  "slices": [
   { "name": "pivot", "keys": [ { "frame": 0, "bounds": { "x": 6, "y": 10, "w": 2, "h": 2 },
                                  "pivot": { "x": 1, "y": 1 } } ] },
   { "name": "strike", "keys": [ { "frame": 0, "bounds": { "x": 7, "y": 11, "w": 9, "h": 2 } } ] }
  ]
 }
})";

inline const std::string ROTATED_JSON = R"({"frames":[
 {"filename":"packed 0.ase","frame":{"x":0,"y":0,"w":2,"h":3},"rotated":true,"trimmed":false,
  "spriteSourceSize":{"x":0,"y":0,"w":3,"h":2},"sourceSize":{"w":3,"h":2},"duration":100}],
 "meta":{"image":"rotated.png","size":{"w":2,"h":3},
  "frameTags":[{"name":"turn","from":0,"to":0,"direction":"forward"}],
  "slices":[
   {"name":"pivot","keys":[{"frame":0,"bounds":{"x":1,"y":0,"w":1,"h":1},"pivot":{"x":0,"y":1}}]},
   {"name":"blade","keys":[{"frame":0,"bounds":{"x":0,"y":0,"w":2,"h":1}}]}
  ]}})";

inline const std::vector<uint8_t> ROTATED_PNG_HEADER = {
    0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x0a,
    0x00, 0x00, 0x00, 0x0d, 0x49, 0x48, 0x44, 0x52,
    0x00, 0x00, 0x00, 0x02, 0x00, 0x00, 0x00, 0x03,
};

} // namespace clip_fixture
