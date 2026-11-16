# Camera and sections

English · [Русский](../../ru/guide/camera-and-sections.md)

`framework::graphics::CameraConfig` holds the view size, dead zone, speed limit, look-ahead,
bounds and pixel alignment. `camera_follow(camera, config, target, facing)` updates the
view center for one tick. `facing` supplies the facing sign. Use `camera_view_center` for the
main view and `camera_layer_center` for a parallax layer. They use the tick when evaluating shake.

`camera_autoscroll.hpp` provides `ScrollLane` in view-center coordinates, `ride_autoscroll`
to follow it, and `settle_autoscroll` to move back toward a supplied goal. The game determines
when the lane takes control and what happens to bodies at a view edge.

## Sections

The game owns section transitions, arena locks, waves and checkpoints. Use the
[object table](scenes-and-levels.md#the-object-classes) to describe the level and choose an
appropriate camera policy for it. Older game rules are available in the
[Neon Rumble snapshot](https://github.com/n0sfer666/like-nes/tree/188ba588373bbb899fe7b9284efb8aa4c7d27451/games/neon-rumble).
