# Levels in Tiled

English · [Русский](../../ru/guide/tiled-levels.md)

Add the map and the PNG images it uses to the game's asset manifest. Images in Tiled paths
must refer to the same files as the texture records.

```text
texture | tiles | pixel | art/tiles.png
level | room | tiled | levels/room.tmj
```

## The map

Use a finite orthogonal JSON map (`.tmj`) with square tiles sized from 1 to 1024 pixels.
Set **Tile Layer Format** to CSV and **Parallax Origin** to 0,0. Map geometry uses pixels
with positive Y down. **Background Color** fills gaps and the area outside the view.

## Tilesets

Use a single image per tileset (`.tsj`), tile dimensions matching the map, and transparency
in the PNG alpha channel. Save the PNG with ordinary (straight) alpha: the bake multiplies colour
by alpha in linear light, so soft edges get no dark fringe. Keep the declared and actual texture sizes in sync. Tiled tile
animations convert milliseconds to fixed ticks. Refer to static tiles when defining their frames.

## Layers

Tile layers draw in map order. Image layers use a texture record. Object layers provide data for
the objects table. Group layer offsets add, and parallax and opacity multiply into the children.
Invisible layers are skipped.

### Parallax

Use `parallaxx` and `parallaxy` for the movement factors. A factor of `1` moves with the map,
`0.5` moves at half speed and `0` fixes that axis on screen. If a background image is
intentionally partial in Y, set the boolean property `cover_y = false`. This retains the X
coverage check. The bake uses the map's background color where layers leave gaps.

## Collision

Mark one tile layer with the boolean property `collision = true`. Add `visible_too = true`
to draw that layer. Set a tileset tile's string property `flags` to the geometry words it needs.

| Flags | Geometry |
|---|---|
| `empty` | No collision |
| `solid` | Solid tile |
| `solid oneway` | Platform that holds from above |
| `solid slope_br`, `solid slope_bl`, `solid slope_tr`, `solid slope_tl` | Slopes with a right angle in the named corner |

A horizontal flip mirrors a slope. Vertical or diagonal flips of a collision slope are refused.

The separate string property `tags` lists the tile's names separated by whitespace,
for example `entrance region_A`. A tagged tile may have any supported geometry, or no `flags`
property for a marker without geometry. Names are case-sensitive, unique on the tile, and use
ASCII letters, digits, `_`, `.` and `-`. In a pipe-format map use `tag=entrance | tag=region_A`
in its legend. At runtime, `TileGrid::tag_count`, `tag_at` and `has_tag` query the tags by cell.
The game gives the names meaning.

## Objects

The bake records names, classes, supported shapes and custom properties. Supported shapes are
points, rectangles and polygons. Properties may be strings, integers, floats or booleans.
The special rectangle class `bounds` is used for coverage. Games interpret their own classes
through the object table. See [Scenes and levels](scenes-and-levels.md).

## Checking a level after editing it

Save the source and bake it through the [SDK manifest](sdk-and-your-game.md#bake-bundles).
`scene::load_level` reads the collision, visual and object tables from the bundle. If the bundle contains a v1 tilemap, SDK 0.2 reports that it needs to be rebuilt from source.
