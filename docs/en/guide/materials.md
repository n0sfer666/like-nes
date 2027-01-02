# Materials and your own effects

English · [Русский](../../ru/guide/materials.md)

A material is an effect for a sprite: a flash, an outline, scanlines. The engine supplies the
vertex stage, the bindings and the output encoding. The game writes one WGSL function per effect
and a `.mat` file with names and parameters. The complete project is
[docs/examples/sdk/materials](../../examples/sdk/materials/).

## The effect

<!-- snippet: docs/examples/sdk/materials/game.wgsl#scanlines -->
```wgsl
fn fs_scanlines(s: Sprite) -> vec4f {
    let c = sprite_color(s);
    let light = mix(1.0, aux_at(s).r, s.p0.x);
    return vec4f(c.rgb * light, c.a);
}
```
<!-- /snippet -->

| Name | What it gives |
|---|---|
| `sprite_color(s)` | the sprite texel multiplied by the quad tint |
| `sprite_at(s, off)` | the texel `off` texels away, without the tint; transparent outside the sprite's cell |
| `aux_at(s)` | the texture of slot 1, texel for texel from the corner of the cell, repeated |
| `to_linear(rgb)` | an authored sRGB color converted to linear light |
| `s.p0`, `s.p1` | the eight parameter values |
| `s.tint` | the quad tint as authored: sRGB, not multiplied by alpha |

Sprite color arrives linear and multiplied by alpha, and the function returns color in the same
form. `sprite_color` has already applied the tint. Colors in parameters and `s.tint` are authored in
sRGB: pass their `rgb` through `to_linear` and multiply by alpha.

## The material file

<!-- snippet: docs/examples/sdk/materials/game.mat -->
```text
material | scanlines | fs_scanlines | alpha
param | strength | scalar | fraction | 0.5
tex | pattern | scanline_pattern | 1 | data

material | melt | fs_melt | alpha
param | threshold | scalar | fraction | 0
tex | noise | noise_rgba | 1 | data
```
<!-- /snippet -->

`material` names the material, its function and the blend mode: `alpha`, `opaque` or `additive`.
`param` declares a `color`, `vec4`, `vec2` or `scalar` with its default value. The unit is `raw`,
`fraction`, `pixels` or `degrees`. Pixels are texels of the art; degrees reach the effect as
radians. Separate the numbers of one value with commas:

```text
param | edge_color | color | raw | 1, 0.6, 0.2, 1
```

`tex` puts a texture into slot 1.

Parameters fill `p0` and then `p1` in declaration order, without alignment. Declare a color or a
`vec4` first: after a scalar it would be split between `p0` and `p1`, and the baker does not report
that. After one color the first scalar is `s.p1.x`; without a color it is `s.p0.x`. A variant with
other defaults is an `instance`:

```text
instance | faint_scanlines | scanlines
set | strength | 0.2
```

## The second texture

The effect reads it with `aux_at`. List the game's own textures in a manifest:

<!-- snippet: docs/examples/sdk/materials/textures.manifest -->
```text
texture|scanline_pattern|pixel|scanlines.png|data
```
<!-- /snippet -->

The `data` mark says that the bytes are numbers rather than color. The effect gets them unchanged.
Put the same mark in the manifest and in the `.mat` file: a mismatch is an error. Without the mark
the texture is a color, and the effect gets it linear and multiplied by alpha.

A texture that the game's bundle does not have is taken from the library bundle passed to
`add_materials`. If neither has it, loading fails; the baker does not check this. This is how
`melt` gets `noise_rgba`: the noise has equally many texels of every level, so a threshold of 0.5
removes exactly half of a 64×64 sprite.

## Bake

<!-- snippet: docs/examples/sdk/materials/CMakeLists.txt#bake -->
```cmake
like_nes_bake_materials(sdk_materials MATERIALS game.mat EFFECTS game.wgsl
                        OUT game.bundle TEXTURES textures.manifest)
```
<!-- /snippet -->

`TEXTURES` is optional. The bundle lands next to the executable together with `library.bundle`, and
in `assets/` on mobile. Editing the `.mat` file, the effects, the manifest or a PNG bakes it again.
The name in `OUT` must differ from the other bundles of the target. An error in an effect names the
line of the game's file: `game.wgsl:3:13: error: …`.

Without CMake, run the baker directly:

```sh
/absolute/path/to/sdk/bin/assetc --materials game.mat game.wgsl game.bundle --textures textures.manifest
```

## Load and draw

Include `material_set.hpp` and `quad_batch.hpp`. The library ships `flash`, `outline` and
`dissolve`; load them as a second set. `Bundle` here maps a file next to the executable and opens it
as `asset::BundleView`.

<!-- snippet: docs/examples/sdk/materials/main.cpp#load -->
```cpp
Bundle game;
Bundle library;
if (!game.open("game.bundle") || !library.open("library.bundle")) return false;
render::MaterialSet game_effects;
render::MaterialSet library_effects;
if (!renderer.add_materials(game.view, game_effects, &library.view)) return false;
if (!renderer.add_materials(library.view, library_effects)) return false;
```
<!-- /snippet -->

`add_materials` builds the pipelines, so call it while loading. It returns `false` and prints the
reason if a texture is missing or its mark does not match. Look names up once and keep the numbers:

<!-- snippet: docs/examples/sdk/materials/main.cpp#params -->
```cpp
const std::optional<uint32_t> material = set.find(name);
if (!material) return false;
const std::optional<uint32_t> slot = set.slot(*material, param);
if (!slot) return false;
render::QuadParams values = set.defaults(*material);
values.value[*slot] = value;
```
<!-- /snippet -->

`QuadRun::material` is the material number, `NO_MATERIAL` draws a plain sprite. `QuadRun::params`
is the index of the `QuadParams` of the first quad in the run; every quad of the run has its own.

<!-- snippet: docs/examples/sdk/materials/main.cpp#draw -->
```cpp
if (!renderer.upload(scene.quads, SIDE * CELLS, SIDE, scene.params)) return false;
const std::vector<uint8_t> pixels = draw_offscreen(gpu, renderer, scene.runs, SIDE * CELLS, SIDE);
```
<!-- /snippet -->

The example draws one frame without a window, reads the pixels back and compares them with the
expected ones. In a game, pass the runs to `QuadRenderer::draw` inside your render pass.

## Shapes

The same effect can paint a shape: a baked mesh, a live field or a [ribbon](ribbons.md#your-own-effect). Add a fifth field, `shapes`, to the
material:

```text
material | melt | fs_melt | alpha | shapes
```

Only a marked material gets the pipelines for shapes, and an `instance` takes the mark of its base.
`opaque` together with `shapes` is an error: an opaque material would darken the smoothed edge. A
shape drawn with an unmarked material is skipped and counted in `unshaded()` of its renderer.

The effect does not change. The engine smooths the edge of the shape after the effect. What the
functions give on a shape:

| Name | On a shape |
|---|---|
| `sprite_color(s)` | the paint of the shape at this point: a color, a gradient or a texel |
| `sprite_at(s, off)` | the paint `off` away; transparent outside the bounding box of the shape |
| `s.tint` | white for a color and a gradient, the tint for a texture; on a ribbon, multiplied by the color of its profile |
| `s.cell` | the bounding box of the shape; for a texture, its rectangle in texels |
| `aux_at(s)` | the second texture, repeated from the corner of `s.cell` |
| `s.path` | on a ribbon, the distance along the path and from its middle line, in units of the ribbon; on a [live ribbon](ribbons.md#live-ribbons), with the part that is gone; zeros on everything else |

Without a texture, `off` and `s.texel` are in units of the shape, before its scale, so the second
texture grows together with the shape. With a texture `s.texel` is not rounded, and it leaves `s.cell`
where the rectangle of the texture is smaller than the shape: a pattern that needs whole texels takes
`floor(s.texel)`.

On a ribbon with its [texture along the path](ribbons.md#texture-along-the-path) `sprite_at` goes along the path
and passes from one repeat to the next. Across the ribbon it is transparent outside the texture.

The effect does not see the contour, so `outline` draws no outline on a shape. On a field the effect
paints the fill, and the engine draws the stroke over it with the blending of the material: with
`additive`, the stroke is added to the background too.

A paint and a material can be stored under a name in a `.shape` file. This is a recipe:

```text
recipe|dusk|gradient|0,0|ff0000|1,0|0000ff
material|melt
edge|soft

scale|1|4
shape|badge|evenodd|dusk
path|M-12 -12H12V12H-12Z
```

The paint is `solid|<color>`, `gradient|<x,y>|<color>|<x,y>|<color>` or
`texture|<name>|<x,y,w,h in texels>|<x,y,w,h>|<color>`. The axis of a gradient and the last rectangle
are shares of the bounding box of the shape, from 0 to 1. `edge` is `soft` by default. `RecipeBook`
from `recipe_book.hpp` finds textures and materials by name while loading, takes the first marked
material of that name in the order of the sets, and returns the paint for a shape; change its colors
and parameters before each `push`.

## Limits

- The second texture must be `pixel` in the manifest. A compressed `hd` texture is refused.
- The second texture is used whole. An effect cannot be given one cell of an atlas.
- An effect draws only inside the sprite's cell. An outline needs a transparent margin in the art
  at least as wide as the outline.
- A material has at most eight parameter values: two colors, or one color and four scalars.
- The engine uses the prefixes `quad_`, `shape_`, `mesh_`, `field_` and `ribbon_` in effect modules, and its types
  start with `Quad`, `Shape`, `Mesh`, `Field` and `Ribbon`. Do not start your own names with them.
