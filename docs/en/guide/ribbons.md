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
inline constexpr uint32_t MAX_RIBBONS = 4;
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
| `closed` | joins the last point to the first |
| `soft` | smooth edges, on by default |

A ribbon thinner than a pixel does not break up: it becomes more transparent.

Gradients and textures are laid over the ribbon as over any other shape: in its coordinates, not along
the path. To change the color along the path, use the profile.

### Profile

A profile has up to four stops. `at` is the place from 0 to 1, `width` multiplies the width of the ribbon,
`rgba` multiplies the color of the paint. Values between stops change evenly. The stops go in order of `at`.

Move `to` from 0 to 1 and the ribbon draws itself. With `RibbonProfile::Visible` the profile shrinks with
the visible part, so a pointed tail stays pointed. With `RibbonProfile::Whole` every place on the path
keeps its width and color.

### When a ribbon is not drawn

- `push` returns `false` and `rejected()` grows: a wrong value, such as a negative width, more than four
  stops or `from` greater than `to`. Materials with your own effects do not work with ribbons yet and are
  rejected too.
- `push` returns `false` and `dropped()` grows: no room in the arrays. If the draw list is full,
  `draws.dropped()` counts the ribbon instead.
- `push` returns `true`, but there is nothing to draw: the width is zero, `from` equals `to`, or all the
  points coincide. This is not an error.

Neighboring points closer than 1/256 of a pixel become one; `coincident()` counts the removed ones.

### Transparent ribbons

Corners of a semi-transparent ribbon do not darken. Places where the ribbon crosses itself do. If a path
turns in a knot tighter than half the width, small gaps are possible there.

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

If the device has no storage buffers in the fragment shader either, `init` returns `false`.
