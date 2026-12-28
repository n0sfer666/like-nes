# Bodies and kinematic movement

English · [Русский](../../ru/guide/bodies-and-hits.md)

SDK 0.2 provides collision geometry and kinematic movement. The game owns combat roles such
as hit, hurt and push, and defines damage, invulnerability and hitstop.

## Kinematic body

Include `kinematic_body.hpp`, `slide.hpp`, and `push.hpp` when using the installed SDK.
`framework::kinematic::KinematicBody` stores position, velocity, wall and ceiling contact,
ground contact, the supporting body ID, whether the support is one-way, and `crushed`.
`CollisionShape` holds the physics shape and layer mask. `CollisionScene` can query a physics
world, a tile grid or both.

`move_and_slide(scene, shape, travel, max_slope, body)` sweeps along the requested displacement,
slides along contacts, clips velocity and updates contact state. The caller selects the floor
and ceiling slope limit. Use `probe_ground` or `cast_nearest` for read-only queries.
`moved_by_world(scene, shape, dt, body)` applies support movement and pushes and records whether
the body is crushed. The game chooses its response.

## The tick of a fight

Use `physics::Aabb` and `physics::overlaps` for intersection. Read the frame's
[named areas](aseprite-animations.md#named-areas-and-the-pivot) and apply the game's hit rules
at its chosen tick. Previous game code is available in the [Neon Rumble snapshot](https://github.com/n0sfer666/like-nes/tree/188ba588373bbb899fe7b9284efb8aa4c7d27451/games/neon-rumble).
