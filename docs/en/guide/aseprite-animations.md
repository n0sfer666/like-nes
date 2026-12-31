# Animations in Aseprite

English · [Русский](../../ru/guide/aseprite-animations.md)

Bake the sheet PNG as a texture. Add a clip record referencing the Aseprite JSON that names
that same image.

```text
texture | monk_sheet | pixel | art/monk.png
clips | monk | aseprite | art/monk.json
```

## Exporting the sheet

In **File → Export Sprite Sheet**, choose **By Rows**, set the number of columns to fit the
texture, and enable **JSON Data**, **Array**, **Tags** and **Slices**. Keep **Ignore Empty**,
**Merge Duplicates**, and the split options off so each source frame has its own entry.
Trimming is supported and affects the frame anchor. The same export is available on the command line.

```sh
aseprite -b monk.ase --sheet monk.png --sheet-type rows --sheet-columns 8 --data monk.json --format json-array --list-tags --list-slices
```

Adjust the column count for the actual sheet. [Aseprite CLI](https://aseprite.org/docs/cli/)

## Clips

Each frame tag becomes one clip. Supported directions are `forward`, `reverse`, `pingpong`
and `pingpong_reverse`. A tag loops when it has no repeat count. Repeat `1` plays it once,
including a single out-and-back cycle for ping-pong. Frame duration is converted from
milliseconds to 60 Hz ticks.

## Named areas and the pivot

Each regular slice defines a named rectangle. A frame can contain multiple distinct names.
Names are case-sensitive and use ASCII letters, digits, `_`, `.` and `-`. The reserved
`pivot` slice places the frame anchor. A slice key applies until the next key. A **0×0**
rectangle disables that area from the key's frame onward.

Read areas with `frame_boxes(view, frame)` or look one up with
`find_box(view, frame, name, area)`. Coordinates are relative to the pivot. At placement,
`CelPlace::rotation` turns the frame and its areas around that point in screen coordinates
with Y down. Use `Clockwise` and `CounterClockwise` for 90° turns and `Half` for 180°.
`flip_h` mirrors the rotated result. Gameplay roles and overlay colors are chosen by the game.

SDK 0.2 accepts compatible JSON with `rotated: true`. It treats the atlas image as packed
90° clockwise. The JSON `frame.w/h` describe dimensions in the atlas and `spriteSourceSize`
describes unrotated dimensions. The importer keeps the pivot and slices in logical coordinates.

## Events

Put comma-separated `<frame>:<event>` entries in tag user data. With `3:step,7:swing`, the
events belong to the fourth and eighth frames of the tag. The clip timeline delivers the
event when playback reaches its frame.

## Without Aseprite

For an image from another editor, use `clips | monk | sheet | art/monk.sheet` and describe the
regular grid in a text file.

```text
image|monk.png
grid|32|32
clip|idle|row=0|from=0|to=1|ticks=6|loop
box|idle|0|body|0|-16|8|16
event|idle|1|step
```

Coordinates are whole pixels from the cell's pivot at bottom centre. Supply `image` and
`grid` before the first clip. `.sheet` areas apply to the selected clip frame.

## Trimming empty pixels

A frame is drawn as a rectangle, and its transparent corners cost as much as the picture. Mark the sheet
with `trim` in the last field, and the bake builds a mesh of up to 16 vertices around the visible part of
every frame.

```text
texture | monk_sheet | pixel | art/monk.png | trim
```

The bake reports the share of empty pixels before and after. The meshes go to the `trims` section. Open it with
`TrimTable::open` and pass the table to `load_trims(renderer, table, guids)` once, where `guids` lists the GUID
of every texture in the order of `add_texture`. Clip frames already carry the number of their mesh. For a sprite
that shows a whole picture, put `table.whole(guid, w, h)` into `TextureSize::trim`. When no mesh saves enough,
the bundle has no `trims` section and there is nothing to load.

A renderer holds one table, and the next `load_trims` replaces it. A mesh of another texture is ignored, and the
whole run is drawn as full rectangles. The picture stays the same with or without meshes, as long as the size given to
`upload` equals the size of the target or differs by a power of two. At any other stretch, and for a
sprite turned by an arbitrary angle, single pixels may differ.

Only fully transparent pixels are removed. A sprite with an effect is drawn as a full rectangle, since
the effect may paint outside the picture. Tiles are not trimmed, and a texture baked with `hd` or marked
`data` cannot be.

## Looking at the result

Build `clip_dump` from the engine checkout and run it on the baked bundle to inspect names
and events. The reader asks you to rebuild when a bundle contains an older clip section. The engine
tests use small PNG, JSON and `.sheet` inputs. An export from a live Aseprite has not been run on the
current clip format: compare the dump of your first export with the source file.
