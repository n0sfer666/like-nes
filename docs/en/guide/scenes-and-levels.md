# Scenes and levels

English · [Русский](../../ru/guide/scenes-and-levels.md)

A `framework::scene::Scene` references a schedule and user data. `SceneStack` holds up to
four scenes and queues up to eight `push`, `pop` and `replace` commands. Call `apply()` at the
point where the application wants queued transitions to take effect. `run(tick)` executes the
top scene. Keep its schedule and user data alive while the stack can reference them.

`resim(tick)` replays the top scene. Stack transitions submitted during resimulation or from a
running rollback scene return `SceneResult::Rollback`. The game submits confirmed transitions
outside `run` and `resim`.

## Loading a level

In `level_load.hpp`, `open_level` resolves the named collision, visual and object tables.
Use `load_level` to also load the level's textures, or call `load_textures` after inspecting
the level. `load_clips` opens the separate clip table when the game requests it.
A failure reports `LoadError`. Keep the bundle storage alive while using a loaded level.

## The object classes

The [Tiled importer](tiled-levels.md#objects) stores object names, classes and properties.
The game supplies its own handlers for classes and uses the SDK's neutral geometry and scene
operations. Previous game structures are available in the [Neon Rumble snapshot](https://github.com/n0sfer666/like-nes/tree/188ba588373bbb899fe7b9284efb8aa4c7d27451/games/neon-rumble).
