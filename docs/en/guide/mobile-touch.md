# Touch controls on a phone

English · [Русский](../../ru/guide/mobile-touch.md)

The mobile shell delivers an individual pointer ID, phase and logical point coordinates.
`framework::touch::TouchSource` turns those events into buttons and axes on `InputEngine`.
The game maps those inputs to its own actions through an input preset.

## Author a layout

Add a record such as `touch | controls | layout | assets/touch.txt` to the asset manifest.
A layout contains one floating stick and up to five buttons identified by `a` through `e`.

```text
stick | 48
button | a | bottom-right | 72 | 64 | 40
button | b | top-left | 24.5 | 16 | 20
```

Button fields give the ID, safe-area corner, horizontal and vertical offsets inward to the
centre, and radius. The units are logical screen points. Use `touch:a` and `touch:b` in the
input preset to assign those buttons. A layout change takes effect after rebaking the bundle.

## Connect the touch source

Open the baked layout with `read_layout`, pass it to `TouchSource::set_layout` and bind the
source to an `InputEngine`. Supply the logical view size and safe-area insets to `set_view`.
Translate a mobile pointer event to `touch::Phase`, keep its full `intptr_t` ID and convert its
point coordinates to `fix32` before calling `pointer`. Call `cancel` when the shell cancels
the gesture. A view change also releases held controls because their coordinates have changed.

Use `button`, `stick_base` and `stick_knob` to draw the controls in the same logical space.
The current safe area can shift when the device rotates or when the surface is rebuilt.

## Gamepads and haptic feedback

The game decides which player uses the gamepad or the screen. The separate
[local Lobby](hotseat.md) can manage device assignments and notices.

Use `haptic::pulse({haptic::Kind::Phone}, 128, 30)` for the phone, or
`haptic::pulse({haptic::Kind::Pad, slot}, 128, 30)` for a pad. Strength is 0–255 and the duration
is milliseconds. A zero strength or duration cancels a pulse. The mobile shell owns initiation,
pause and shutdown of haptics. Check the actual motor on a physical phone or pad.

## Background persistence

Implement `mobile::Game::save` for synchronous persistent writes. iOS calls it under a background
task. Android calls it for `SAVE_STATE` and attempts it again at `STOP`. Use `suspend` to pause
activity. Surface detach and attach can be repeated during one game instance.

## Physical verification

Check the layout of your game on a real device. On the same build and layout, hold the stick and try each button
with the other thumb in both landscape orientations. Check that system cancellation, backgrounding
and rotation release held inputs. Record the device, OS and resolution, missed presses and
accidental presses, and the same scene before and after returning from the background.
