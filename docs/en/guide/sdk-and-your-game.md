# The SDK and your own game

English · [Русский](../../ru/guide/sdk-and-your-game.md)

A game is a separate CMake project that links an installed like-nes SDK. Build the engine on
the host first. The SDK version stamp is `0.2.0-dev` and the CMake package version is `0.2.0`.

## Install the SDK into a prefix

Run these commands from the engine checkout after the [build prerequisites](../getting-started/prerequisites.md)
are in place. Replace `/absolute/path/to/sdk` with an empty destination.

```sh
cmake -S . -B build-sdk-release -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build-sdk-release --target like_nes_sdk
cmake --install build-sdk-release --config Release --component sdk --prefix /absolute/path/to/sdk
```

Release installs the public headers, static libraries, CMake package, WebGPU runtime, desktop
`assetc` and the SDK's material and light library at `share/like-nes/library.bundle`. From a
separate build configured with `-DCMAKE_BUILD_TYPE=Debug`, build the same target and install
`--config Debug --component sdk` into the same prefix. Use the same feature options in both builds.

Use `find_package(like-nes 0.2 CONFIG REQUIRED)` and link `like-nes::engine` in your project.
Add `like-nes::window` for a desktop window and native input, or `like-nes::net_core` when you
use the base network interfaces. After creating a desktop executable, call
`like_nes_add_game(target)` to place the WebGPU runtime beside it and match the SDK's MSVC runtime.

The [minimal consumer](../../examples/sdk/) uses only installed files.

```sh
cmake -S docs/examples/sdk -B build-sdk-consumer -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH=/absolute/path/to/sdk
cmake --build build-sdk-consumer
./build-sdk-consumer/sdk_consumer
```

On Windows configure and build from an x64 Visual Studio tools prompt. Run `sdk_consumer.exe`.

## Optional Lobby components

Build a Lobby using its own target, `local_lobby` or `net_lobby`. Install it using the
corresponding `--component` into the SDK prefix. Install its Release and Debug archives when
the prefix has both configurations. The consumer requests it with
`find_package(like-nes 0.2 CONFIG REQUIRED COMPONENTS local_lobby)` and links
`like-nes::local_lobby`. Use `net_lobby` in both places for the network component.
The minimal consumer accepts `-DLIKE_NES_COMPONENT=local_lobby` or `net_lobby`.

The [local Lobby](hotseat.md) takes explicit device assignments and reports events. The
network one coordinates a session; the game supplies its settings and compatibility policy.
The base package contains input and networking primitives and is usable on its own.

## A mobile prefix

Install a desktop SDK from the **same version and Git revision** first. Configure the mobile
SDK with `-DLIKE_NES_HOST_PREFIX=/absolute/path/to/sdk`. The mobile build copies the verified
`library.bundle` from that desktop prefix. Use a separate prefix for each target.

For iOS Simulator, configure with `-DCMAKE_SYSTEM_NAME=iOS -DCMAKE_OSX_SYSROOT=iphonesimulator
-DCMAKE_OSX_ARCHITECTURES=arm64 -DCMAKE_OSX_DEPLOYMENT_TARGET=17.0`. For a device, use
`-DCMAKE_OSX_SYSROOT=iphoneos`. For Android, set `CMAKE_TOOLCHAIN_FILE` to the NDK's
`build/cmake/android.toolchain.cmake`, and set `-DANDROID_ABI=arm64-v8a` or `x86_64` and
`-DANDROID_PLATFORM=android-29`. Build `like_nes_sdk` and install `--component sdk` for that target.

Configure your game with the same target options, pass
`-Dlike-nes_DIR=/absolute/mobile/prefix/lib/cmake/like-nes` and set `LIKE_NES_HOST_PREFIX`
to the desktop prefix if the game bakes content. The package's `like_nes_mobile_app` creates the
platform target. The game supplies `mobile::make_game()` and implements `mobile::Game`.

## Bake bundles

The SDK builds `library.bundle`. The game defines its manifest and its own bundle:

```sh
/absolute/path/to/sdk/bin/assetc --manifest game.manifest game.bundle
```

Paths in the manifest are relative to it. `like_nes_bake(target MANIFEST game.manifest OUT game.bundle)`
adds the bake to the CMake build, tracks source dependencies and places both bundles with the
target. On mobile it uses the desktop tool, and the app receives the bundles in `assets/`.
Sprite effects have their own function, `like_nes_bake_materials`: see [Materials and your own
effects](materials.md).

For custom record kinds, build a desktop tool against the installed SDK. Include
`assetc_manifest_mode.hpp` and pass the game's kind table to `asset::manifest::run_manifest`.
Link `like-nes::assetc_core` and `like-nes::engine`. The engine target supplies the public include
directories and C++20 settings. Apply `like_nes_add_game` to the tool target for its runtime setup.

Pass the tool target name as `TOOL` in the same desktop build. For cross-compilation, build the
tool on the host against the matching desktop prefix. Generate its stamp from the package's build
ID with `file(GENERATE OUTPUT "$<TARGET_FILE:game_assetc>.like-nes-build" CONTENT "${_ln_build}\n")`
for a target named `game_assetc`. Pass the absolute path of that binary in `TOOL`.

Rebake content from source when migrating clip or tilemap sections from v1. See
[Aseprite animations](aseprite-animations.md), [Levels in Tiled](tiled-levels.md)
and the [SDK composition check](../../../.context/gates/sdk-composition.md).

## Tuning files

Use one `.tune` file per topic. The game supplies the list of required keys for
each topic. Put comments on their own lines with `#`.

```text
# Movement
walk_speed | 2.5 | 0..8 step 0.5 | Ground speed
jump_speed | 8.5 | 0..16 step 0.5 | Initial jump speed
```

Keys start with a lowercase ASCII letter and may also contain digits and underscores.
Each required key appears once. Descriptions end at the line break and cannot
contain `|` or `#`. Values, bounds and steps are decimal Q16.16 numbers. The step
must be positive, and a value must be in range and on the grid measured from the
minimum. A topic supports up to 4,096 keys and 1 MiB of source text.

Register a `.tune` kind in the game's desktop baker and call
`asset::manifest::bake_tune` from `assetc_tune.hpp`, passing the schema for the
logical asset name. The same schema goes to `framework::tune::open` from
`tune.hpp` to validate and read the versioned section at startup.

For live tuning, the game starts `framework::tune::Reload` from `tune_reload.hpp`
and calls `poll_at_tick` at the tick boundary. Each reload validates all configured
files. A rejected update leaves the last published values in place. In regular
play, load the baked values only. In tuning mode, the game disables network
play and replay recording.

The editor can call `save_value` as the sole writer of a file. It checks the new
value and replaces the file atomically, preserving the bytes around the value.
