# Ribbons

English · [Русский](../../ru/guide/ribbons.md)

Draw a wide line along a path: trails, ropes, lightning, outlines. A ribbon can bend smoothly, change
its width and color along the way, and show only a part of the path. The code on this page is from
[docs/examples/sdk/shapes](../../examples/sdk/shapes/), the project of the guide
[Shapes and your own render pass](shapes.md). Read that one first: ribbons go into the same draw list.

## Set up

The game owns the memory, as with other shapes. One array is for ribbons, the other for the points
of all ribbons in the frame:

<!-- snippet: docs/examples/sdk/shapes/ribbons.hpp#room -->
```cpp
inline constexpr uint32_t MAX_RIBBONS = 8;
inline constexpr uint32_t MAX_RIBBON_POINTS = 256;

struct Ribbons {
    render::RibbonPoint points[MAX_RIBBON_POINTS];
    render::RibbonShape shapes[MAX_RIBBONS];
    render::RibbonList list{points, shapes};
    render::RibbonRenderer renderer;

    bool start(const GpuContext& gpu, const render::PassFormat& format);
    bool fill(render::DrawList& draws);
    bool upload(const render::DrawList& draws, const render::QuadRenderer& quads);
};
```
<!-- /snippet -->

Create the renderer once, with the same format as the other renderers:

<!-- snippet: docs/examples/sdk/shapes/ribbons.cpp#start -->
```cpp
return renderer.init(gpu.device, gpu.queue, format, MAX_RIBBONS, MAX_RIBBON_POINTS);
```
<!-- /snippet -->

Both capacities count everything in the list, including ribbons that are off the screen. If the list
holds more, `upload` returns `false` and no ribbon is drawn.

## A ribbon along a curve

<!-- snippet: docs/examples/sdk/shapes/ribbons.cpp#trail -->
```cpp
const render::Point controls[] = {{-20, 20}, {-20, -28}, {20, -28}, {20, 20}};
render::Point path[64];
uint32_t count = 0;
if (!render::ribbon_bezier(controls, 0.25f, path, count)) return false;

const render::RibbonStop profile[] = {{.at = 0, .width = 0.25f}, {.at = 1, .width = 1}};
const render::RibbonStyle style = {
    .fill = render::paint_solid(LEAF), .width = 8, .join = render::RibbonJoin::Round,
    .cap = render::RibbonCap::Round, .profile = profile};
return list.push(draws, BACK, std::span(path).first(count), {.at = {288, 32}}, style);
```
<!-- /snippet -->

`push` takes a broken line: two points or more. Curves are turned into points by separate functions, see
[Curves](#curves). If you already have points, for example the last positions of a projectile, pass
them directly.

Points are in units of the ribbon. `ShapePlace` puts them on the screen: `at` is in pixels, `y` points
down, `dir` turns the ribbon and `scale` enlarges it together with its width.

| Field of `RibbonStyle` | What it does |
|---|---|
| `fill` | the paint: `paint_solid`, `paint_gradient` or `paint_texture` |
| `width` | the full width, in units of the ribbon |
| `join` | corners: `Miter` (sharp, the default), `Bevel` (cut) or `Round` |
| `miter` | the longest sharp corner, in widths of the ribbon; a corner beyond it is cut. 4 by default |
| `cap` | ends: `Butt` (cut at the last point, the default), `Square` (half a width longer) or `Round` |
| `from`, `to` | the visible part of the path, from 0 to 1 by length |
| `profile` | width and color along the ribbon, see below |
| `along` | what the profile is stretched over: `Visible` part (the default) or the `Whole` path |
| `dash` | dashes: the length, the gap and the shift, see below |
| `texture` | lays the texture of `fill` along the path, see below |
| `closed` | joins the last point to the first |
| `soft` | smooth edges, on by default |
| `once` | paints every pixel once, even where the ribbon crosses itself; off by default, see below |

A ribbon thinner than a pixel does not break up: it becomes more transparent.

Gradients and textures are laid over the ribbon as over any other shape: in its coordinates, not along
the path. To change the color along the path, use the profile. To lay a texture along the path, set the field
`texture`.

### Profile

A profile has up to four stops. `at` is the place from 0 to 1, `width` multiplies the width of the ribbon,
`rgba` multiplies the color of the paint. Values between stops change evenly. The stops go in order of `at`.

Move `to` from 0 to 1 and the ribbon draws itself. With `RibbonProfile::Visible` the profile shrinks with
the visible part, so a pointed tail stays pointed. With `RibbonProfile::Whole` every place on the path
keeps its width and color.

### Dashes

`dash = {8, 4}` breaks the ribbon into dashes of 8 with gaps of 4, in units of the ribbon. A third number shifts
the pattern: change it every frame and the dashes run along the path. A growing shift moves them towards the start.

- Every dash ends as the ribbon does, by `cap`. `Square` and `Round` make a dash longer by half a width on each
  side, so leave a gap wider than the ribbon.
- A dash of zero length with a `Round` cap is a dot, with `Square` it is a square. With `Butt` there is nothing
  to draw.
- The pattern starts at the start of the whole path, even if `from` hides it.
- On a closed ribbon the dash and the gap are stretched or shrunk a little, so that a whole number of them fits
  and there is no torn dash at the joint.
- Dashes that come closer than a pixel become one even tone.

### Texture along the path

`texture = {.along_path = true}` repeats the texture of `fill` along the path and bends it with the ribbon:
a rope, a chain, a road. The picture is as tall as the ribbon is wide. Its right side looks forward along the path,
its top is on the left.

- By default the picture keeps its proportions. To set the length of one repeat, in units of the ribbon, write
  `.repeat = 16`. A repeat shorter than a pixel is drawn one pixel long.
- Of `paint_texture`, only the texture, its rectangle in texels and the tint are used. The place and the size
  do not change the picture, but the size must be above zero.
- The pattern starts at the start of the whole path, even if `from` hides it. `Square` and `Round` ends continue it.
- On a closed ribbon the repeat is stretched or shrunk a little, so that a whole number of them fits and the
  joint does not show.
- Where the profile makes the ribbon narrower, the picture is squeezed across. The length of the repeat stays.
- Dashes cut the texture and do not move it.

### When a ribbon is not drawn

- `push` returns `false` and `rejected()` grows: a wrong value, such as a negative width or dash, more than
  four stops, `from` greater than `to` or `along_path` without a texture in `fill`.
- `push` returns `false` and `dropped()` grows: no room in the arrays. If the draw list is full,
  `draws.dropped()` counts the ribbon instead.
- `push` returns `true`, but there is nothing to draw: the width is zero, `from` equals `to`, all the
  points coincide, or the dashes have no length and no cap. This is not an error.
- `push` returns `true` and `unstenciled()` of the renderer grows after `upload`: the ribbon has `once`, but the
  target has no stencil. The next section tells how to add it.

Neighboring points closer than 1/256 of a pixel become one; `coincident()` counts the removed ones.

### Transparent ribbons

Corners of a semi-transparent ribbon do not darken. Places where the ribbon crosses itself do. If a path
turns in a knot tighter than half the width, small gaps are possible there.

To keep the crossings as light as the rest, set `once = true`. The part that comes earlier along the path stays
on top, and the later part shows only where the earlier one left the pixel empty: between dashes, for example.

This needs a stencil in the target. Follow [Depth](shapes.md#depth), but use the format
`WGPUTextureFormat_Depth24PlusStencil8` instead of `WGPUTextureFormat_Depth24Plus`. `draw_frame` clears the
stencil itself. With `draw_runs`, clear it to 0 at the start of the pass.

- Each ribbon is on its own: two ribbons that overlap still darken. So do two contours of one baked line.
- Where two smooth edges of one ribbon meet, the pixel takes one of them, so single pixels can be lighter.
- Such a ribbon costs two draw calls, and one more for every group of them in a row. An ordinary ribbon shares
  its call with its neighbors, so turn `once` on only where you see the difference.
- Small gaps in tight knots remain.

## Curves

`ribbon_bezier` takes a chain of cubic curves: the starting point, then three points for each curve.
`ribbon_catmull_rom` draws a smooth curve through the given points:

<!-- snippet: docs/examples/sdk/shapes/ribbons.cpp#ring -->
```cpp
const render::Point through[] = {{0, -10}, {10, 0}, {0, 10}, {-10, 0}};
render::Point path[64];
uint32_t count = 0;
if (!render::ribbon_catmull_rom(through, 0.25f, path, count, true)) return false;

const render::RibbonStyle style = {.fill = render::paint_solid(GOLD), .width = 4, .closed = true};
return list.push(draws, BACK, std::span(path).first(count), {.at = {288, 42}}, style);
```
<!-- /snippet -->

For a closed curve, do not repeat the first point at the end. Pass `true` to the function and set `closed`
in the style.

The second argument is the tolerance: how far the broken line may be from the curve, in units of the
ribbon. `0.25f` divided by `scale` is a quarter of a pixel, which is not noticeable. The functions choose
the number of points themselves.

For wide ribbons along a curve, take `RibbonJoin::Round`: it keeps this precision at the edge of the ribbon
too. With a sharp corner the error at the edge grows with the width.

Both functions return `false` in two cases:

- `count` is 0: the input is wrong. The tolerance is not positive, a number is not finite, or the chain does
  not have 3n + 1 points.
- `count` is greater than 0: the buffer is too small, and `count` is the size you need. Nothing is written
  to the buffer.

The buffer must not overlap the input points.

## Live ribbons

A trail behind a ship or a swinging rope changes every frame. `render::LiveRibbon` keeps the points of such a line
between frames. Name the largest number of points when you create it: memory is taken once, and the ribbon never grows
beyond it.

<!-- snippet: docs/examples/sdk/shapes/live.hpp#room -->
```cpp
render::LiveRibbon wake_{4};
render::LiveRibbon cord_{9};
```
<!-- /snippet -->

For a trail, add one point at a time. When there is no room left, the oldest point goes away:

<!-- snippet: docs/examples/sdk/shapes/live.cpp#wake -->
```cpp
if (!wake_.add_point(ship)) return false;
const render::RibbonStyle style = {.fill = render::paint_solid(SKY), .width = 8, .dash = {6, 3}};
return list.push(draws, BACK, wake_.path(), {.at = {390, 16}}, style);
```
<!-- /snippet -->

The ribbon remembers the length of the part that is gone. Dashes, the texture along the path and `s.path.x` of an
effect are counted from the very first point, so the pattern of an open ribbon stays where it was drawn and does not crawl after
the ship. With `closed` it does move: the dashes and the texture are fitted to the length of the ring anew.

For a rope, give all the points anew every frame. The pattern is then counted from the first of them:

<!-- snippet: docs/examples/sdk/shapes/live.cpp#cord -->
```cpp
std::array<render::Point, 9> points;
for (uint32_t i = 0; i < points.size(); ++i) {
    const float t = static_cast<float>(i) / 8;
    points[i] = {48 * t, sag * 4 * t * (1 - t)};
}
if (!cord_.set_points(points)) return false;
const render::RibbonStyle style = {.fill = render::paint_solid(ROSE), .width = 6, .join = render::RibbonJoin::Round};
return list.push(draws, BACK, cord_.path(), {.at = {392, 36}}, style);
```
<!-- /snippet -->

- `add_point` returns `false` if a coordinate is infinite or NaN. `set_points` returns `false` in the same case, and also
  if there are more points than room. The ribbon keeps its old points.
- A point is taken every time you add it, even if the ship stands still: the trail catches up with the ship and
  disappears. To keep the trail, do not add a point until the ship moves.
- The length of a trail depends on the distance between its points. Add them at every simulation step, not at every
  frame, and the trail is the same at any frame rate.
- `clear()` forgets the points and the length. Call it when the ship jumps to another place, otherwise a line is
  drawn across the screen.
- Take `path()` again after every change: it points at the memory of the ribbon and does not copy it. Passing
  `points()` to `push` draws the same line but loses the length, and the pattern crawls.
- `s.path.x` grows with the whole way, so it does not tell how close a place is to the end of the trail. To fade the
  end out, use the profile.
- On a very long way `s.path.x` loses precision: after a million units it is rounded to 1/16. Dashes and the
  texture are not affected.

To thin the trail out towards its end, use a [profile](#profile): the point `at = 0` is the oldest one.

## Ribbons from a file

A line that does not change can be drawn in a vector editor and baked, like a shape. Its look is stored next
to it as a recipe:

<!-- snippet: docs/examples/sdk/shapes/lines.shape -->
```text
recipe|rope|solid|ffcc00
material|dash
width|8

recipe|rim|solid|e04060
width|4
join|round

scale|1|4
ribbon|rope|rope
path|M-24 0H24

shape|plate|nonzero
stroke|rim
path|M-12 -12H12V12H-12Z
```
<!-- /snippet -->

`ribbon|<name>|<recipe>` starts a ribbon, and the `path` lines under it are its contours. A contour with `Z`
at the end is closed, one without `Z` is open. Every contour is a separate line with its own ends.

`stroke|<recipe>` under a `shape` bakes the outline of that shape, one per shape. The line runs along the
border, half of its width on each side. Find it by the name of the shape.

The line `width` makes a recipe a ribbon recipe, so it is required. A ribbon recipe cannot fill a shape,
and a recipe without `width` cannot paint a ribbon: the baker refuses both and names the place. The other
lines are optional:

| Line | What it sets |
|---|---|
| `width\|8` | the full width, in units of the ribbon |
| `join\|miter\|4`, `join\|bevel`, `join\|round` | corners; the number is the longest sharp corner |
| `cap\|butt`, `cap\|square`, `cap\|round` | ends |
| `pattern\|dash\|8\|4`, `pattern\|dash\|8\|4\|2` | dashes: the length, the gap and the shift |
| `pattern\|texture`, `pattern\|texture\|16` | the texture of the recipe along the path; the number is the length of the repeat |
| `overlap\|once` | paints every pixel of the line once, the field `once` |
| `profile\|visible\|0,0.25\|1,1,ff0000` | the profile: `visible` or `whole`, then up to four stops `place,width` or `place,width,color` |

Put `scale|<min>|<max>` above the first ribbon or shape. The other lines of a recipe are described in
[Materials](materials.md#shapes), the way to bake in [Shapes](shapes.md#a-baked-shape).

The recipe `rope` names a material, so there are two bundles, one for the lines and one for the effects:

<!-- snippet: docs/examples/sdk/shapes/CMakeLists.txt#lines -->
```cmake
like_nes_bake(sdk_shapes MANIFEST lines.manifest OUT lines.bundle)
like_nes_bake_materials(sdk_shapes MATERIALS lines.mat EFFECTS lines.wgsl OUT effects.bundle)
```
<!-- /snippet -->

Load the tables of ribbons and recipes. `Bundle` is the same as in [Shapes](shapes.md#a-baked-shape):

<!-- snippet: docs/examples/sdk/shapes/lines.cpp#load -->
```cpp
framework::graphics::RecipeTable table;
if (!bundle.open("lines.bundle") || !effects.open("effects.bundle")) return false;
if (!bundle.table("ribbons", ribbons) || !bundle.table("recipes", table)) return false;
if (!quads.add_materials(effects.view, materials)) return false;
const render::MaterialSet* const sets[] = {&materials};
std::string error;
if (!recipes.load(table, {.textures = {}, .materials = sets, .shapes = nullptr, .ribbons = &ribbons}, error)) {
    std::printf("%s\n", error.c_str());
    return false;
}
```
<!-- /snippet -->

To draw, find the ribbon by name, take its look from the recipe and call `push_ribbon`:

<!-- snippet: docs/examples/sdk/shapes/lines.cpp#push -->
```cpp
const framework::graphics::RibbonView ribbon = ribbons.find(name);
if (ribbon.row == nullptr) return false;
const render::FieldBounds box = framework::graphics::ribbon_box(*ribbon.row);
const framework::graphics::RibbonLook look = recipes.ribbon_look(ribbon.row->recipe, box);
return framework::graphics::push_ribbon(list, draws, BACK, ribbon, place, look);
```
<!-- /snippet -->

The ribbon and the outline of the shape are drawn the same way:

<!-- snippet: docs/examples/sdk/shapes/lines.cpp#names -->
```cpp
return push(list, draws, "rope", {.at = {352, 8}}) && push(list, draws, "plate", {.at = {352, 40}});
```
<!-- /snippet -->

`push_ribbon` copies the points into your `RibbonList`, so leave room for them: one place in the array of
ribbons for each contour. If it returns `false`, some of the contours may be in the list already.

`look.style` is a `RibbonStyle`. Change its color, `from` and `to` before the call, if you need to.

**Take the look again after every `load` of the recipe book.** `RibbonLook` points at the profile stops inside
the book, and `load` replaces them. The simplest way is to take it every frame, as above.

## Your own effect

A material marked with `shapes` paints ribbons too, see [Materials](materials.md#shapes). Name it in the recipe
with `material`, as `rope` does above, or pass `render::ShapeMaterial` as the last argument of `push`.

On a ribbon the effect also knows its place along the line. `s.path.x` is the distance from the start of the
path, `s.path.y` is the distance from the middle line, both in units of the ribbon. Plain dashes need no effect,
the field `dash` draws them. This one shows how to use the place:

<!-- snippet: docs/examples/sdk/shapes/lines.wgsl#dash -->
```wgsl
fn fs_dash(s: Sprite) -> vec4f {
    let place = fract((s.path.x + s.p0.y) / s.p0.x);
    return sprite_color(s) * step(place, 0.5);
}
```
<!-- /snippet -->

The distance is counted from the start of the whole path, even if `from` hides its beginning: the dashes stay
in place while the ribbon draws itself. To move them, change the parameter `shift` every frame. `s.path.y` is
positive on the right, if you look along the path. On a [live ribbon](#live-ribbons) the distance also includes the
part that is gone.

Ribbons whose material has no mark are not drawn, `unshaded()` of the renderer counts them.

## Draw the frame

Call `upload` after `draws.build`, with the size of the area you draw into:

<!-- snippet: docs/examples/sdk/shapes/ribbons.cpp#upload -->
```cpp
return renderer.upload(list, draws, quads, WIDTH, HEIGHT);
```
<!-- /snippet -->

Then give the renderer to the frame as the last field of `FrameDraws`:

<!-- snippet: docs/examples/sdk/shapes/main.cpp#frame -->
```cpp
timer.begin_frame();
target.submit([&](WGPUCommandEncoder encoder) {
    const render::FrameDraws draws = {screen.quads, screen.fields, screen.meshes, runs, &ribbons.renderer};
    count = render::draw_frame(encoder, target.frame(), draws, passes, copy, &timer);
});
timer.end_frame();
```
<!-- /snippet -->

Without this field ribbons are skipped, and `FrameCount::ribbons_skipped` counts them.

Inside a render pass of your own, call the `draw_runs` that takes `FrameDraws`. It counts skipped ribbons
in `RunsSkipped::ribbons`. The `draw_runs` that takes the renderers one by one knows nothing about ribbons:
it skips them and does not report it.

## Ribbons off the screen

`upload` skips ribbons that are wholly off the screen, so you do not have to check this yourself. `culled()`
tells how many were skipped. A ribbon is taken or skipped as a whole: if one end of a long ribbon is visible,
all of its points are sent.

`untextured()` counts the ribbons whose texture is missing. It includes ribbons off the screen.

## Older GPUs

The GPU builds ribbons from points itself. For this it needs storage buffers in the vertex shader, and some
devices, mostly phones with OpenGL ES, do not have them. There the CPU does this work. The renderer
chooses by itself, and the picture is the same. `built_on_cpu()` tells which way was chosen.

To test the second way on your computer, pass `render::RibbonBuild::Cpu` as the last argument of `init`.
If your ribbons use effects, pass it to `QuadRenderer::init` too: an effect is prepared for one way only.
Ribbons whose effect was prepared for the other way are not drawn, and `unshaded()` counts them.

If the device has no storage buffers in the fragment shader either, `init` returns `false`.
