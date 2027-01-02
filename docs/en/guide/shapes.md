# Shapes and your own render pass

English · [Русский](../../ru/guide/shapes.md)

Draw shapes without textures: circles, bars, icons, smooth blobs. Then put a render pass of your own
between the layers and see how long each pass takes on the GPU. The complete project is
[docs/examples/sdk/shapes](../../examples/sdk/shapes/). It draws a frame without a window and checks
its pixels.

There are three kinds of shape:

| Kind | Where it comes from | Use it for |
|---|---|---|
| field | built in code on every frame | things that change: health bars, blobs that merge |
| mesh | an outline in a `.shape` file, baked | icons and complex outlines with holes |
| ribbon | a path of points, built on every frame | trails, ropes, lines; they have [a page of their own](ribbons.md) |

All of them are smooth at any scale and rotation.

## Set up

Create the renderers once. `format` is the format of the target, described under
[Depth](#depth). The numbers are capacities. Give each renderer at least the
capacity of its list: if the list holds more, `upload` returns `false` and none of its shapes are drawn.

<!-- snippet: docs/examples/sdk/shapes/screen.cpp#start -->
```cpp
return quads.init(gpu.device, gpu.queue, format, 1) &&
       fields.init(gpu.device, gpu.queue, format, MAX_SHAPES, MAX_FIELDS) &&
       meshes.init(gpu.device, gpu.queue, format, MAX_MESHES);
```
<!-- /snippet -->

The lists do not own memory. The game gives them arrays:

<!-- snippet: docs/examples/sdk/shapes/scene.hpp#capacity -->
```cpp
inline constexpr uint32_t MAX_ITEMS = 16;
inline constexpr uint32_t MAX_SHAPES = 8;
inline constexpr uint32_t MAX_FIELDS = 16;
inline constexpr uint32_t MAX_MESHES = 4;

struct Lists {
    render::DrawItem items[MAX_ITEMS];
    uint64_t keys[MAX_ITEMS];
    render::DrawRun runs[MAX_ITEMS];
    render::FieldCell cells[MAX_FIELDS];
    render::ShapeInstance shapes[MAX_SHAPES];
    render::MeshInstance instances[MAX_MESHES];

    render::DrawList draws{items, keys};
    render::FieldList fields{cells, shapes};
    render::MeshList meshes{instances};
};
```
<!-- /snippet -->

`DrawList` keeps the order of everything in the frame. `FieldList` and `MeshList` keep the shapes
themselves. Clear all three at the start of a frame.

## The first shape

<!-- snippet: docs/examples/sdk/shapes/scene.cpp#field -->
```cpp
const render::ShapeStyle style = {
    .fill = render::paint_solid(SKY), .stroke = 4, .stroke_rgba = WHITE};
return lists.fields.push(lists.draws, BACK, render::field_circle({}, 20), {.at = {32, 32}}, style);
```
<!-- /snippet -->

The number after the list is the layer. A smaller layer is drawn first; within a layer the order of
`push` decides. The builders in `field_make.hpp` make a circle, an ellipse, a ring, an arc, a sector,
a capsule, a rectangle, a rounded rectangle and a regular polygon. Positions are in pixels of the
screen, `y` points down. `ShapePlace` also takes `dir`, a unit direction, and `scale`.

The paint is `paint_solid`, `paint_gradient`, `paint_texture` or `paint_none`. The stroke goes inwards
from the edge. Its width is in units of the shape, so it grows with `scale`.

`push` returns `false` if the shape is not drawn. `rejected()` counts shapes with wrong values, such as
a zero radius; `dropped()` counts shapes that did not fit. The draw list has its own capacity: when it is
full, `push` returns `false` and `draws.dropped()` counts the shape.

## Merge fields

Up to 16 fields can form one shape. `merge` is the radius within which their edges flow together; 0
gives a plain union:

<!-- snippet: docs/examples/sdk/shapes/scene.cpp#merge -->
```cpp
const render::Field drops[] = {render::field_circle({-13, 0}, 12), render::field_circle({13, 0}, 12)};
const render::ShapeStyle style = {.fill = render::paint_solid(ROSE), .merge = 16};
return lists.fields.push(lists.draws, BACK, drops, {.at = {96, 32}}, style);
```
<!-- /snippet -->

## A baked shape

Draw the outline in any vector editor and copy the `d` attribute of its path into a `.shape` file:

<!-- snippet: docs/examples/sdk/shapes/badge.shape -->
```text
recipe|gold|solid|ffcc00

scale|1|4
shape|badge|evenodd|gold
path|M-24 -24H24V24H-24Z M-8 -8H8V8H-8Z
```
<!-- /snippet -->

Commands must be absolute (uppercase), and every contour ends with `Z`. `scale` names the smallest and
the largest scale you will draw at: the baker picks the precision of curves from it. `evenodd` turns
the inner contour into a hole, `nonzero` is the other SVG rule. `recipe` stores a paint under a name;
its other forms are described in [Materials](materials.md#shapes).

List the file in a manifest and bake it:

<!-- snippet: docs/examples/sdk/shapes/shapes.manifest -->
```text
shapes|badge|badge.shape
```
<!-- /snippet -->

<!-- snippet: docs/examples/sdk/shapes/CMakeLists.txt#bake -->
```cmake
like_nes_bake(sdk_shapes MANIFEST shapes.manifest OUT shapes.bundle)
```
<!-- /snippet -->

Load the bundle once. `Bundle` here maps a file next to the executable and finds a table by name:

<!-- snippet: docs/examples/sdk/shapes/screen.cpp#load -->
```cpp
framework::graphics::RecipeTable table;
if (!bundle.open("shapes.bundle")) return false;
if (!bundle.table("shapes", shapes) || !bundle.table("recipes", table)) return false;
if (!framework::graphics::load_shapes(meshes, shapes)) return false;
std::string error;
if (!recipes.load(table, {.textures = {}, .materials = {}, .shapes = &shapes}, error)) {
    std::printf("%s\n", error.c_str());
    return false;
}
```
<!-- /snippet -->

Then push the shape. `Look` is a copy of the recipe: change its color before `push` if you need
another one.

<!-- snippet: docs/examples/sdk/shapes/scene.cpp#badge -->
```cpp
const uint32_t badge = screen.shapes.index_of("badge");
const framework::graphics::ShapeRow* row = screen.shapes.shape(badge).row;
if (!row) return false;
const framework::graphics::Look look = screen.recipes.look(row->recipe, framework::graphics::shape_box(*row));
return lists.meshes.push(lists.draws, FRONT, badge, {.at = {160, 32}}, look.fill, look.soft, look.material);
```
<!-- /snippet -->

A mesh has no stroke of its own: bake one with `stroke`, see [Ribbons](ribbons.md#ribbons-from-a-file). To paint a shape with your own effect, mark the material with `shapes`, see
[Materials](materials.md#shapes).

## Draw the frame

When everything is pushed, sort the list and send the shapes to the GPU:

<!-- snippet: docs/examples/sdk/shapes/scene.cpp#close -->
```cpp
const uint32_t count = lists.draws.build(lists.runs);
if (!screen.fields.upload(lists.fields, lists.draws, screen.quads, WIDTH, HEIGHT)) return {};
if (!screen.meshes.upload(lists.meshes, lists.draws, screen.quads, WIDTH, HEIGHT)) return {};
return std::span<const render::DrawRun>(lists.runs).first(count);
```
<!-- /snippet -->

The size passed to `upload` is the size of the area you draw into, in pixels. Sprites go into the
same list as `DrawKind::Quads` runs, and `QuadRenderer::upload` sends them.

`draw_frame` opens and closes the render passes itself. The last field of `FrameDraws` is for
[ribbons](ribbons.md), leave it out if you have none:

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

The target names the texture, its views and the clear color:

<!-- snippet: docs/examples/sdk/shapes/target.cpp#target -->
```cpp
return {.texture = color_, .color = color_view_, .depth = depth_view_, .clear = {0, 0, 0, 1}};
```
<!-- /snippet -->

The texture needs `CopySrc` if a pass of yours reads the frame. A window surface usually cannot be
copied: draw into your own texture, then onto the screen. To draw into a part of the target, set
`FrameTarget::area`; the size passed to `upload` must equal the size of the area.

If the game has a render pass of its own and only needs shapes inside it, call `render::draw_runs`
there. It cannot call passes of the game: it skips them and counts them in its last argument.

## Depth

Depth is off by default. With depth, the engine draws the opaque middles of meshes first, front to
back, so the GPU does not paint pixels that will be covered. The picture stays the same. It can pay
off when large baked shapes overlap; measure it on your scene with the
[timer](#how-long-a-pass-takes).

Give the depth format to all renderers:

<!-- snippet: docs/examples/sdk/shapes/main.cpp#format -->
```cpp
const render::PassFormat format(WGPUTextureFormat_RGBA8Unorm, WGPUTextureFormat_Depth24Plus);
```
<!-- /snippet -->

and add a depth texture of the same size:

<!-- snippet: docs/examples/sdk/shapes/target.cpp#textures -->
```cpp
WGPUTextureDescriptor desc = {};
desc.dimension = WGPUTextureDimension_2D;
desc.size = WGPUExtent3D{width, height, 1};
desc.mipLevelCount = 1;
desc.sampleCount = 1;
desc.format = format.color;
desc.usage = WGPUTextureUsage_RenderAttachment | WGPUTextureUsage_CopySrc;
color_ = wgpuDeviceCreateTexture(gpu.device, &desc);
desc.format = format.depth;
desc.usage = WGPUTextureUsage_RenderAttachment;
depth_ = wgpuDeviceCreateTexture(gpu.device, &desc);
```
<!-- /snippet -->

`draw_frame` clears depth itself. With `draw_runs`, clear it to 1 at the start of the pass, and draw
only one list with meshes per clear: every list has its own depth scale, and a second list would be
hidden behind the first. If the format has a stencil, clear it to 0 too:
[ribbons](ribbons.md#transparent-ribbons) use it.

## Your own pass

A pass of the game is an entry in the same list: it has a layer, and it sees what the layers below
have drawn. Describe the passes once:

<!-- snippet: docs/examples/sdk/shapes/main.cpp#passes -->
```cpp
const Wave wave(gpu, format.color);
const render::GamePass passes[] = {
    {.name = "wave", .reads_frame = true, .writes_frame = true,
     .draw = [&wave](const render::PassContext& context) { wave.draw(context); }}};
render::FrameCopy copy;
copy.init(gpu.device);
```
<!-- /snippet -->

Put the pass between the layers. The number is its index in `passes`:

<!-- snippet: docs/examples/sdk/shapes/scene.cpp#layers -->
```cpp
return lists.fields.push(lists.draws, BACK, render::field_rect({}, 8, 32), middle, bar) &&
       render::push_pass(lists.draws, WAVE, wave) &&
       lists.fields.push(lists.draws, ABOVE, render::field_rect({}, 2, 32), middle, line);
```
<!-- /snippet -->

Here the wave bends the bar beneath it and leaves the line above it straight. The function records
the commands:

<!-- snippet: docs/examples/sdk/shapes/wave.cpp#wave -->
```cpp
void Wave::draw(const render::PassContext& context) const {
    WGPUBindGroupEntry frame = {};
    frame.textureView = context.frame;
    WGPUBindGroupDescriptor desc = {};
    desc.layout = layout_;
    desc.entryCount = 1;
    desc.entries = &frame;
    WGPUBindGroup group = wgpuDeviceCreateBindGroup(device_, &desc);

    WGPURenderPassEncoder pass = context.begin();
    wgpuRenderPassEncoderSetPipeline(pass, pipeline_);
    wgpuRenderPassEncoderSetBindGroup(pass, 0, group, 0, nullptr);
    wgpuRenderPassEncoderSetScissorRect(pass, CELL * 3, 0, CELL, CELL);
    wgpuRenderPassEncoderDraw(pass, 3, 1, 0, 0);
    wgpuRenderPassEncoderEnd(pass);
    wgpuRenderPassEncoderRelease(pass);
    wgpuBindGroupRelease(group);
}
```
<!-- /snippet -->

What the function gets in `PassContext`:

| Field | What it is |
|---|---|
| `frame` | a copy of the frame so far, only with `reads_frame` |
| `target` | the target to draw into, only with `writes_frame` |
| `encoder` | the encoder of the frame, for passes into your own textures and for compute |
| `format`, `width`, `height` | the format and size of the target |
| `area` | the area from `FrameTarget`; all zeros mean the whole target |

You get exactly what you declared. Without `reads_frame`, `frame` is null; without `writes_frame`,
`target` is null and `begin()` returns null.

- `begin()` opens a render pass that keeps the picture under it. It has no depth. The viewport covers
  the whole target: set the area yourself.
- `begin(desc)` opens a pass with your description, for example into your own texture. The timer
  measures passes opened either way. Leave `timestampWrites` empty in it: in the frames it measures, the
  timer puts its own there.
- End every pass you open, and do not finish the encoder.
- Every pass with `reads_frame` costs one copy of the frame. All of them share one texture. Its view
  changes when the size or format of the target changes, so do not keep a bind group with it longer
  than a frame.
- A pass with a wrong index or without a function is skipped, and so is a reader whose frame cannot
  be copied. Without `FrameTarget::texture` every pass is skipped. `FrameCount::skipped` counts them.

## How long a pass takes

Ask for timestamps before `init`:

<!-- snippet: docs/examples/sdk/shapes/main.cpp#gpu -->
```cpp
GpuContext gpu;
gpu.timestamps = true;
if (!gpu.init(nullptr)) {
    std::printf("sdk-shapes: FAIL: no GPU adapter\n");
    return 1;
}
```
<!-- /snippet -->

Create the timer once. The number is how many render passes a frame can have. Every pass of yours can
split the drawing of the engine in two, so leave room:

<!-- snippet: docs/examples/sdk/shapes/main.cpp#timer -->
```cpp
render::PassTimer timer;
if (!timer.init(gpu.device, gpu.queue, MAX_PASSES)) std::printf("sdk-shapes: this GPU gives no pass times\n");
```
<!-- /snippet -->

Call `begin_frame` before recording and `end_frame` after submitting, as shown above, and pass the
timer to `draw_frame`. Then read the result at any moment:

<!-- snippet: docs/examples/sdk/shapes/main.cpp#times -->
```cpp
for (const render::PassTime& time : timer.times()) std::printf("sdk-shapes: GPU: %s %.3f ms\n", time.name, time.ms);
```
<!-- /snippet -->

The times arrive a few frames late, because the timer never waits for the GPU. The engine's own parts
are called `draw`, your passes have the names you gave them. The timer keeps a pointer to the name, not a
copy: use a string literal or a string that lives as long as the timer. `frame_ms()` is the
time from the start of the first measured pass to the end of the last one, pauses included. A pass that only clears and draws nothing may be missing from the list: some
GPUs give it no time.

If the GPU cannot measure time, `init` returns `false`, the list stays empty and the frame is drawn as
usual. `init` itself takes at least 100 ms: it compares the GPU clock with the clock of the computer.
Compute passes are not measured.

`unmeasured()` counts the passes of the current frame that got no place, while `times()` belongs to an
earlier frame. Either there are more passes than you asked for, or the timer is still waiting for earlier
frames. The second is normal when the GPU is two or more frames behind: some frames are not measured, and
`times()` keeps the last result. Shut the timer down before the device.
