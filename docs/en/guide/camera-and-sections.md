# Camera and sections

English · [Русский](../../ru/guide/camera-and-sections.md)

In a brawler the camera is a rule of the game, not a decoration: it locks the players in an arena
until the wave is beaten, keeps them inside the view and pushes them forward in an autoscroll. So
the camera lives in the simulation, in the snapshot and the world hash, and the level decides with
it where a fight starts. A level can also switch from the street with depth to a platformer and
back. This page covers the camera, the sections, the arenas with their waves and the checkpoints.

The objects these rules read — `arena`, `section`, `autoscroll`, `checkpoint`, `bounds` and `spawn`
— are laid out in Tiled and described in [Scenes and
levels](scenes-and-levels.md#the-object-classes); conveyors, lifts, ropes and projectiles are
covered there as well. The headers are `stage_camera.hpp`, `stage_step.hpp`, `stage_sections.hpp`,
`platform_world.hpp`, `stage_waves.hpp`, `wave_step.hpp`, `wave_facts.hpp`, `next_arena.hpp`,
`level_progress.hpp` and `checkpoint_step.hpp`, in the namespace `framework::brawl`. They are
game sources in `games/neon-rumble/sim/`, compiled by `rumble_sim` against the SDK (see [The SDK and your own game](sdk-and-your-game.md)).

## The level step

`step_stage` is [`step_brawl`](bodies-and-hits.md#the-tick-of-a-fight) for a level. In one call it
moves the lifts and conveyors, the ropes, lets the bodies spawned this tick enter their section,
moves every body, changes sections, steps the camera and resolves the hits. Waves, checkpoints and
deaths come after it, as separate calls of the game. Neon Rumble runs a level like this; the bodies
of a new wave are spawned by the game from the facts `step_waves` returns:

[Excerpt in Git history](https://github.com/n0sfer666/like-nes/blob/188ba588373bbb899fe7b9284efb8aa4c7d27451/games/neon-rumble/src/rumble_wave.cpp#L60-L92)
<!-- /snippet -->

## The camera

The SDK policy is `graphics::Autoscroll` in `camera_autoscroll.hpp`. `settle_autoscroll`
returns each axis toward a supplied goal with a configurable share (zero clamps to one);
`ride_autoscroll` follows a `ScrollLane` expressed in view centers. The game converts the level's
rectangle into that lane and keeps its arena clamp and leash. `StageCamera.autoscroll` stores
this policy state; its hash retains the same field order.

`StageCamera` holds the `center` of the view, the locked `arena` (`NO_ARENA`, -1, when none) and the
state of the autoscroll. Screen shake is not here: it is a decoration of the renderer's
`graphics::Camera` and never touches the simulation. `step_camera` runs inside `step_stage`:

1. no player is alive — the camera stays where it is;
2. `center.x` is the middle of the span of the living players along `x`;
3. in a `belt` section `center.y` does not follow; in a `platform` section it follows the middle of
   the players on screen with a dead zone of `PlatformWorld::dead_y` pixels (24 in Neon Rumble);
4. an autoscroll moves the center (see below);
5. the center is clamped to the locked arena, then to the `bounds` of the level;
6. the **leash** puts every living player back inside the view zone (**384 × 216**): its velocity
   along the clamped axis becomes 0.

The game sets the center itself only when a level opens: Neon Rumble puts it at player 1, clamped,
and sets `StageWaves::seen` to the same `x`.

**Autoscroll.** While the center is inside an `autoscroll` rectangle, the camera rides it once at
its `speed` along its `axis`; it does not ride it again when the players come back. When the ride
ends the camera returns to the players at `max(|speed|, gap / 8)` per tick, so it neither jumps nor
drags. A player that the leash of an `x` autoscroll pushes into a wall gets `Body::crushed`; what
that means — damage, a respawn — is the game's decision.

The generic helpers accept dimensions: `viewport_fit(screen, zone, limit)` uses the same zone and
limit as `check_layer_cover(map, objects, error, zone, limit)` at bake time. Their defaults remain
384×216 and 576×312. Both clamp a limit smaller than the zone to the zone; a zero zone is refused.

## Sections

A `section` rectangle sets the mode of the level along `x`: the first section with `x0 ≤ x < x1`
wins, and outside every section the level is a `belt`. In a `platform` section a body is driven by
the engine's character controller, the one a platformer uses; `PlatformWorld` holds its collision
scene, the hull, the move profile and the tick length. Neon Rumble uses a hull of 8 × 32 half-size,
60 ticks per second and the default profile. The state of every body in a platform section — its
`EntId` and its controller — sits in `StageSections`, which has its own hash.

- A body changes section only on the ground; in the air the change waits for the landing.
- When the point it would land on in the new section is taken by a tile or another body, it does not
  enter: its `x` is held at the border.
- A body spawned straight into a platform section on a taken point is moved to the nearest free
  point inside the section, a body width at a time, right first and then left (see
  [Hotseat](hotseat.md#joining-a-running-level)).
- Hits land only between bodies in the same mode.

## Arenas and waves

`StageWaves` holds the last cleared arena, the current wave, the lull and the `seen` position of the
camera. `step_waves(waves, camera, pool, kinds, seats, level, rules, facts)` runs after the level
step:

- With no arena locked, it takes the **next arena**: the one with the smallest `id` above the last
  cleared. It is locked when the center has reached or passed the point it will be clamped to there,
  measured from `seen` to the new center, so a fast camera cannot skip it. `facts.locked` is set and
  the first wave starts.
- A wave starts with every `spawn` of that arena and wave whose `players` is at most the number of
  present seats. `facts.starts` lists them; the game spawns the bodies (up to the pool, the rest in
  `facts.dropped`). The number of players is read when a wave starts, so a player who joins or
  leaves changes the next wave, not this one.
- A wave is cleared when no fighter of a team other than 0 is left (`facts.cleared`). The next wave
  comes after `WaveRules::lull` ticks (120 in Neon Rumble); after the last one the arena is released
  (`facts.released`), the camera is free and `cleared` moves on.

`next_arena(level, cleared)` is that same rule as a function, and returns `nullptr` when every arena
is cleared. A game that needs to know whether a fight is still ahead calls it instead of keeping its
own copy. Neon Rumble widens the street up to the end of the platform section only when no arena is
left:

[Excerpt in Git history](https://github.com/n0sfer666/like-nes/blob/188ba588373bbb899fe7b9284efb8aa4c7d27451/games/neon-rumble/src/rumble_platform.cpp#L51-L58)
<!-- /snippet -->

## Checkpoints

`LevelProgress` holds the `order` of the last checkpoint taken. `step_checkpoints` takes a
checkpoint when a living player stands on the ground at or past its `x`, and only one with a larger
`order` than the current. `find_checkpoint(level, order)` returns it, for the game's respawn and for
a player who joins later.

In `level1` of Neon Rumble the street runs from 104 to 1560 with arena 0 at 520..968 and arena 1 at
1176..1560; the platform section with a conveyor runs from 1568 to 2200. See [Levels in
Tiled](tiled-levels.md) for the level itself.
